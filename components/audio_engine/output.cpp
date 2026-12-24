// I2S output. One driver for both pin sets in board_config.h; the onboard set adds MCLK and the ES8311 codec.
// The channel is (re)configured when a track starts with a different output or sample rate.
#include "output.h"

#include "board_config.h"
#include "bsp.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "es8311_codec.h"
#include "esp_check.h"
#include "esp_codec_dev_defaults.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace audio::output {
namespace {
volatile uint32_t s_underruns;  // DMA ran dry: logged on the next write

// In IRAM: with I2S_ISR_IRAM_SAFE the driver calls it while flash (and the cache) is busy.
IRAM_ATTR bool count_underrun(i2s_chan_handle_t, i2s_event_data_t *, void *)
{
    s_underruns = s_underruns + 1;  // only this ISR writes it
    return false;
}

const char *TAG = "audio_out";
i2s_chan_handle_t s_tx;
app::AudioOutput s_output;
uint32_t s_rate;
const audio_codec_if_t *s_es8311;
bool s_amp_on;

gpio_num_t amp_pin() { return s_output == app::AudioOutput::OnboardCodec ? board::AMP_ENABLE_PIN : board::EXT_AMP_ENABLE_PIN; }
bool amp_active_low() { return s_output == app::AudioOutput::OnboardCodec ? board::AMP_ENABLE_ACTIVE_LOW : board::EXT_AMP_ENABLE_ACTIVE_LOW; }

void set_amp(bool on)
{
    s_amp_on = on;
    if (amp_pin() == GPIO_NUM_NC) return;
    gpio_set_level(amp_pin(), on != amp_active_low());
}

esp_err_t open_es8311()
{
    if (s_es8311) return ESP_OK;
    audio_codec_i2c_cfg_t i2c = {};
    i2c.port = board::I2C_PORT;
    i2c.addr = board::ES8311_I2C_ADDR << 1;  // esp_codec_dev takes the 8-bit address
    i2c.bus_handle = bsp::i2c_bus();
    const audio_codec_ctrl_if_t *ctrl = audio_codec_new_i2c_ctrl(&i2c);
    es8311_codec_cfg_t cfg = {};
    cfg.ctrl_if = ctrl;
    cfg.gpio_if = audio_codec_new_gpio();
    cfg.codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC;
    cfg.pa_pin = -1;  // the amp enable pin is driven here, so it also works for external amps
    cfg.use_mclk = true;
    // Equal, so "0 dB" below is 0 dB: the amp's real 5 V made the driver add 3.6 dB in the DAC, which clipped loud music.
    cfg.hw_gain.pa_voltage = cfg.hw_gain.codec_dac_voltage = 3.3;
    s_es8311 = ctrl ? es8311_codec_new(&cfg) : nullptr;
    if (!s_es8311) {
        ESP_LOGE(TAG, "ES8311 not answering at 0x%02x", board::ES8311_I2C_ADDR);
        return ESP_FAIL;
    }
    s_es8311->set_vol(s_es8311, 0);  // volume is applied in software, identically for every output
    return ESP_OK;
}

void close_channel()
{
    if (!s_tx) return;
    set_amp(false);
    i2s_channel_disable(s_tx);
    i2s_del_channel(s_tx);
    s_tx = nullptr;
    if (s_es8311) s_es8311->enable(s_es8311, false);
}

esp_err_t open_channel(app::AudioOutput output, uint32_t rate)
{
    s_output = output;
    const bool onboard = output == app::AudioOutput::OnboardCodec;
    if (amp_pin() != GPIO_NUM_NC) {
        gpio_reset_pin(amp_pin());
        gpio_set_direction(amp_pin(), GPIO_MODE_OUTPUT);
        set_amp(false);
    }

    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan.dma_desc_num = app::I2S_DMA_DESC;
    chan.dma_frame_num = app::I2S_DMA_FRAMES;
    chan.auto_clear_after_cb = true;  // play silence on underrun / pause instead of repeating the last buffer
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan, &s_tx, nullptr), TAG, "new channel");
    i2s_event_callbacks_t cbs = {};
    cbs.on_send_q_ovf = count_underrun;
    i2s_channel_register_event_callback(s_tx, &cbs, nullptr);

    i2s_std_config_t std = {};
    std.clk_cfg.sample_rate_hz = rate;
    std.clk_cfg.clk_src = I2S_CLK_SRC_DEFAULT;
    std.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    std.slot_cfg.data_bit_width = I2S_DATA_BIT_WIDTH_16BIT;
    std.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO;
    std.slot_cfg.slot_mode = I2S_SLOT_MODE_STEREO;
    std.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
    std.slot_cfg.ws_width = 16;
    std.slot_cfg.bit_shift = true;  // Philips format (ES8311, MAX98357A and PCM5102A all default to it)
    std.gpio_cfg.mclk = onboard ? board::I2S_MCLK_PIN : I2S_GPIO_UNUSED;
    std.gpio_cfg.bclk = onboard ? board::I2S_BCLK_PIN : board::EXT_I2S_BCLK_PIN;
    std.gpio_cfg.ws = onboard ? board::I2S_LRC_PIN : board::EXT_I2S_LRC_PIN;
    std.gpio_cfg.dout = onboard ? board::I2S_DOUT_PIN : board::EXT_I2S_DOUT_PIN;
    std.gpio_cfg.din = I2S_GPIO_UNUSED;
    esp_err_t err = i2s_channel_init_std_mode(s_tx, &std);
    if (err == ESP_OK) err = i2s_channel_enable(s_tx);  // MCLK must run before the codec is configured
    if (err == ESP_OK && onboard) err = open_es8311();
    if (err == ESP_OK && onboard) {
        esp_codec_dev_sample_info_t fs = {};
        fs.bits_per_sample = 16;
        fs.channel = 2;
        fs.sample_rate = rate;
        s_es8311->set_fs(s_es8311, &fs);
        s_es8311->enable(s_es8311, true);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S setup failed: %s", esp_err_to_name(err));
        close_channel();
        return err;
    }
    s_rate = rate;
    ESP_LOGI(TAG, "%s output at %lu Hz", onboard ? "onboard ES8311" : "external I2S", (unsigned long)rate);
    return ESP_OK;
}

}  // namespace

esp_err_t start(app::AudioOutput output, uint32_t sample_rate)
{
    if (s_tx && output == s_output && sample_rate == s_rate) return ESP_OK;
    if (s_tx && output == s_output) {  // same pins, new rate: retune the clock only
        i2s_channel_disable(s_tx);
        i2s_std_clk_config_t clk = {};
        clk.sample_rate_hz = sample_rate;
        clk.clk_src = I2S_CLK_SRC_DEFAULT;
        clk.mclk_multiple = I2S_MCLK_MULTIPLE_256;
        esp_err_t err = i2s_channel_reconfig_std_clock(s_tx, &clk);
        if (err == ESP_OK) err = i2s_channel_enable(s_tx);
        if (err == ESP_OK && s_es8311 && output == app::AudioOutput::OnboardCodec) {
            esp_codec_dev_sample_info_t fs = {};
            fs.bits_per_sample = 16;
            fs.channel = 2;
            fs.sample_rate = sample_rate;
            if (s_es8311->set_fs(s_es8311, &fs) != ESP_CODEC_DEV_OK) err = ESP_FAIL;  // the codec kept the old rate's clocks: reopen
        }
        if (err == ESP_OK) {
            s_rate = sample_rate;
            return ESP_OK;
        }
    }
    close_channel();
    return open_channel(output, sample_rate);
}

void write(const int16_t *stereo, size_t frames)
{
    if (!s_tx) return;
    if (!s_amp_on) set_amp(true);  // after the first real samples, so the amp doesn't pop on noise
    size_t written;
    // At most one line a second: the console is a 115200 baud UART, and printing every underrun from this task (the
    // one that's late already) makes it later still.
    static uint32_t seen, logged_at;
    if (const uint32_t n = s_underruns, now = xTaskGetTickCount(); n != seen && now - logged_at >= pdMS_TO_TICKS(1000)) {
        ESP_LOGW(TAG, "I2S underrun x%lu", (unsigned long)(n - seen));
        seen = n;
        logged_at = now;
    }
    i2s_channel_write(s_tx, stereo, frames * 4, &written, portMAX_DELAY);
}

bool stereo() { return s_tx && s_output == app::AudioOutput::ExternalI2S; }

void idle()
{
    if (s_amp_on) set_amp(false);  // auto_clear keeps the DMA playing zeros
}

}  // namespace audio::output
