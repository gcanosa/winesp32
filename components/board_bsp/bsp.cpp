#include "bsp.h"

#include <algorithm>
#include <atomic>
#include <initializer_list>

#include "app_config.h"
#include "board_config.h"
#include "driver/ledc.h"
#include "driver/rtc_io.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7796.h"
#include "esp_lcd_touch_ft5x06.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "internal.h"
#include "nvs.h"

namespace bsp {
namespace {

const char *TAG = "bsp";
i2c_master_bus_handle_t s_i2c;
lv_display_t *s_disp;
lv_indev_t *s_touch;
lv_indev_t *s_encoder;
int s_backlight;

constexpr ledc_mode_t BL_MODE = LEDC_LOW_SPEED_MODE;
esp_lcd_panel_handle_t s_panel;
constexpr ledc_channel_t BL_CHANNEL = LEDC_CHANNEL_0;
constexpr int BL_MAX_DUTY = (1 << 10) - 1;

esp_err_t i2c_init()
{
    i2c_master_bus_config_t cfg = {};
    cfg.i2c_port = board::I2C_PORT;
    cfg.sda_io_num = board::I2C_SDA_PIN;
    cfg.scl_io_num = board::I2C_SCL_PIN;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.glitch_ignore_cnt = 7;
    cfg.flags.enable_internal_pullup = 1;
    return i2c_new_master_bus(&cfg, &s_i2c);
}

esp_err_t backlight_init()
{
    ledc_timer_config_t t = {};
    t.speed_mode = BL_MODE;
    t.duty_resolution = LEDC_TIMER_10_BIT;
    t.timer_num = LEDC_TIMER_0;
    t.freq_hz = 20000;  // above audible range, no coil whine
    t.clk_cfg = LEDC_AUTO_CLK;
    ESP_RETURN_ON_ERROR(ledc_timer_config(&t), TAG, "backlight timer");

    ledc_channel_config_t c = {};
    c.gpio_num = board::LCD_BL_PIN;
    c.speed_mode = BL_MODE;
    c.channel = BL_CHANNEL;
    c.timer_sel = LEDC_TIMER_0;
    c.duty = 0;  // dark until the first frame is drawn
    c.flags.output_invert = board::LCD_BL_ACTIVE_HIGH ? 0 : 1;
    return ledc_channel_config(&c);
}

// LVGL waits for each draw buffer's SPI transfer before reusing it. Without a wait callback it spins on core 0 for
// the whole transfer (~4 ms per 20-line chunk at 40 MHz: core 0 read ~94% busy whenever anything animated). This
// sleeps the LVGL task on a semaphore instead, given by the DMA-done interrupt. The flag (set on LV_EVENT_FLUSH_START,
// cleared by the interrupt) is the truth; the semaphore only wakes, so a stale give costs one extra check.
std::atomic<bool> s_flushing;
SemaphoreHandle_t s_flush_done;

bool flush_done(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *disp)
{
    lv_display_flush_ready(static_cast<lv_display_t *>(disp));
    s_flushing = false;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_flush_done, &woken);
    return woken == pdTRUE;
}

void sleep_while_flushing(esp_lcd_panel_io_handle_t io)
{
    s_flush_done = xSemaphoreCreateBinary();
    esp_lcd_panel_io_callbacks_t cbs = {};
    cbs.on_color_trans_done = flush_done;  // replaces the port's, which only called lv_display_flush_ready()
    esp_lcd_panel_io_register_event_callbacks(io, &cbs, s_disp);
    lvgl_port_lock(0);
    lv_display_add_event_cb(s_disp, [](lv_event_t *) { s_flushing = true; }, LV_EVENT_FLUSH_START, nullptr);
    lv_display_set_flush_wait_cb(s_disp, [](lv_display_t *) {
        while (s_flushing) xSemaphoreTake(s_flush_done, pdMS_TO_TICKS(5));  // timeout: belt and braces
    });
    lvgl_port_unlock();
}

esp_err_t display_init()
{
    spi_bus_config_t bus = {};
    bus.sclk_io_num = board::LCD_SCLK_PIN;
    bus.mosi_io_num = board::LCD_MOSI_PIN;
    bus.miso_io_num = board::LCD_MISO_PIN;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = board::LCD_H_RES * app::LVGL_DRAW_BUF_LINES * 2;
    ESP_RETURN_ON_ERROR(spi_bus_initialize(board::LCD_SPI_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "LCD SPI bus");

    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_spi_config_t io_cfg = {};
    io_cfg.cs_gpio_num = board::LCD_CS_PIN;
    io_cfg.dc_gpio_num = board::LCD_DC_PIN;
    io_cfg.spi_mode = 0;
    io_cfg.pclk_hz = board::LCD_SPI_CLOCK_HZ;
    io_cfg.trans_queue_depth = 10;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.lcd_param_bits = 8;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(board::LCD_SPI_HOST), &io_cfg, &io),
                        TAG, "LCD panel IO");

    esp_lcd_panel_handle_t &panel = s_panel;
    esp_lcd_panel_dev_config_t panel_cfg = {};
    panel_cfg.reset_gpio_num = board::LCD_RST_PIN;  // NC: driver falls back to a software reset command
    panel_cfg.rgb_ele_order = board::LCD_BGR_ORDER ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
    panel_cfg.bits_per_pixel = 16;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7796(io, &panel_cfg, &panel), TAG, "ST7796 panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), TAG, "panel reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), TAG, "panel init");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(panel, board::LCD_INVERT_COLOR), TAG, "panel invert");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), TAG, "panel on");

    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_priority = app::TASK_LVGL.prio;
    port_cfg.task_stack = app::TASK_LVGL.stack;
    port_cfg.task_affinity = app::TASK_LVGL.core;
    ESP_RETURN_ON_ERROR(lvgl_port_init(&port_cfg), TAG, "LVGL port");

    lvgl_port_display_cfg_t disp_cfg = {};
    disp_cfg.io_handle = io;
    disp_cfg.panel_handle = panel;
    disp_cfg.buffer_size = board::LCD_H_RES * app::LVGL_DRAW_BUF_LINES;
    disp_cfg.double_buffer = true;
    disp_cfg.hres = board::LCD_H_RES;
    disp_cfg.vres = board::LCD_V_RES;
    disp_cfg.rotation = {board::LCD_SWAP_XY, board::LCD_MIRROR_X, board::LCD_MIRROR_Y};
    disp_cfg.color_format = LV_COLOR_FORMAT_RGB565;
    disp_cfg.flags.buff_dma = 1;
    disp_cfg.flags.swap_bytes = 1;  // SPI panels expect big-endian RGB565
    s_disp = lvgl_port_add_disp(&disp_cfg);
    if (!s_disp) return ESP_FAIL;
    sleep_while_flushing(io);
    return ESP_OK;
}

// The map for this board's panel, from board_config.h (raw x scaled around its centre, then mirrored, then swapped).
constexpr TouchMap default_touch_map()
{
    constexpr float SCALE = board::TOUCH_Y_SCALE_PCT / 100.f, MID = board::LCD_V_RES / 2.f;
    constexpr float AX = board::TOUCH_MIRROR_X ? -SCALE : SCALE, AY = board::TOUCH_MIRROR_Y ? -1 : 1;
    constexpr float X0 = MID - MID * AX, Y0 = board::TOUCH_MIRROR_Y ? board::LCD_H_RES : 0;
    if (board::TOUCH_SWAP_XY) return {0, AY, Y0, AX, 0, X0};
    return {AX, 0, X0, 0, AY, Y0};
}

constexpr char TOUCH_MAP_KEY[] = "touch_map";
TouchMap s_touch_map = default_touch_map();
TouchPoint s_touch_raw;

void load_touch_map()
{
    nvs_handle_t h;
    if (nvs_open(app::NVS_NAMESPACE, NVS_READONLY, &h) != ESP_OK) return;
    TouchMap m;
    size_t len = sizeof m;
    if (nvs_get_blob(h, TOUCH_MAP_KEY, &m, &len) == ESP_OK && len == sizeof m && m.valid()) s_touch_map = m;
    nvs_close(h);
}

esp_err_t touch_init()
{
    load_touch_map();
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i2c_config_t io_cfg = {};  // same as ESP_LCD_TOUCH_IO_I2C_FT5x06_CONFIG(), which isn't C++-clean
    io_cfg.dev_addr = board::TOUCH_I2C_ADDR;
    io_cfg.scl_speed_hz = board::I2C_CLOCK_HZ;
    io_cfg.control_phase_bytes = 1;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.flags.disable_control_phase = 1;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io_cfg, &io), TAG, "touch IO");

    esp_lcd_touch_config_t cfg = {};
    cfg.x_max = board::LCD_V_RES;  // controller reports in the panel's native portrait frame (320 x 480)
    cfg.y_max = board::LCD_H_RES;
    cfg.rst_gpio_num = board::TOUCH_RST_PIN;
    cfg.int_gpio_num = board::TOUCH_INT_PIN;
    // The driver's own swap / mirror flags stay off: s_touch_map does all of it, so it can be calibrated.
    cfg.process_coordinates = [](esp_lcd_touch_handle_t, uint16_t *x, uint16_t *y, uint16_t *, uint8_t *n, uint8_t) {
        for (int i = *n - 1; i >= 0; i--) {  // the first finger last: it is the one touch_raw() keeps
            s_touch_raw = {float(x[i]), float(y[i])};
            const TouchPoint p = s_touch_map.at(s_touch_raw);
            x[i] = uint16_t(std::clamp(p.x, 0.f, board::LCD_H_RES - 1.f));
            y[i] = uint16_t(std::clamp(p.y, 0.f, board::LCD_V_RES - 1.f));
        }
    };
    esp_lcd_touch_handle_t tp;
    ESP_RETURN_ON_ERROR(esp_lcd_touch_new_i2c_ft5x06(io, &cfg, &tp), TAG, "FT6336 touch");

    lvgl_port_touch_cfg_t touch_cfg = {};
    touch_cfg.disp = s_disp;
    touch_cfg.handle = tp;
    s_touch = lvgl_port_add_touch(&touch_cfg);
    return s_touch ? ESP_OK : ESP_FAIL;
}

}  // namespace

// Pins held through deep sleep (dark backlight, amp off) keep that until released; a wake is a fresh boot.
static void release_sleep_holds()
{
    const struct { gpio_num_t pin; int level; } held[] = {
        {board::LCD_BL_PIN, board::LCD_BL_ACTIVE_HIGH ? 0 : 1},
        {board::AMP_ENABLE_PIN, board::AMP_ENABLE_ACTIVE_LOW ? 1 : 0},
    };
    for (const auto &h : held) {
        gpio_set_direction(h.pin, GPIO_MODE_OUTPUT);
        gpio_set_level(h.pin, h.level);  // same level the hold kept, so releasing it doesn't glitch
        gpio_hold_dis(h.pin);
    }
    gpio_deep_sleep_hold_dis();
    for (gpio_num_t pin : {board::ENCODER_SW_PIN, board::BOOT_KEY_PIN, board::TOUCH_WAKE_PIN}) rtc_gpio_deinit(pin);
}

bool woke_from_sleep() { return esp_sleep_get_wakeup_causes() != 0; }

void deep_sleep()
{
    lvgl_port_lock(0);  // never released: nothing draws from here on
    gpio_reset_pin(board::LCD_BL_PIN);  // off the PWM, then held dark
    gpio_set_direction(board::LCD_BL_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(board::LCD_BL_PIN, board::LCD_BL_ACTIVE_HIGH ? 0 : 1);
    gpio_hold_en(board::LCD_BL_PIN);
    if (s_panel) {
        esp_lcd_panel_disp_on_off(s_panel, false);
        esp_lcd_panel_disp_sleep(s_panel, true);  // ST7796 SLPIN; ignored by drivers without it
    }
    gpio_set_direction(board::AMP_ENABLE_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(board::AMP_ENABLE_PIN, board::AMP_ENABLE_ACTIVE_LOW ? 1 : 0);
    gpio_hold_en(board::AMP_ENABLE_PIN);
    gpio_deep_sleep_hold_en();

    // Wake lines (RTC pull-ups, low = wake). One still low (a finger on the glass, the knob pressed) would wake it at once:
    // wait for it to come up, and leave a line that never does (stuck, or not driven) out.
    uint64_t mask = 0;
    for (gpio_num_t pin : {board::ENCODER_SW_PIN, board::BOOT_KEY_PIN, board::TOUCH_WAKE_PIN}) {
        rtc_gpio_init(pin);
        rtc_gpio_set_direction(pin, RTC_GPIO_MODE_INPUT_ONLY);
        rtc_gpio_pulldown_dis(pin);
        rtc_gpio_pullup_en(pin);
        for (int i = 0; i < 150 && !rtc_gpio_get_level(pin); i++) vTaskDelay(pdMS_TO_TICKS(10));
        if (rtc_gpio_get_level(pin)) mask |= 1ULL << pin;
    }
    esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_deep_sleep_start();
}

esp_err_t init()
{
    if (woke_from_sleep()) release_sleep_holds();
    ESP_RETURN_ON_ERROR(i2c_init(), TAG, "I2C bus");
    ESP_RETURN_ON_ERROR(backlight_init(), TAG, "backlight");
    ESP_RETURN_ON_ERROR(display_init(), TAG, "display");
    // Touch and encoder failures are logged but don't stop the boot: the other input still works.
    if (esp_err_t e = touch_init(); e != ESP_OK) ESP_LOGE(TAG, "touch init failed: %s", esp_err_to_name(e));
    lvgl_port_lock(0);  // the LVGL task is already running; creating an indev must not race it
    esp_err_t enc_err = detail::encoder_init(s_disp, &s_encoder);
    lvgl_port_unlock();
    if (enc_err != ESP_OK) ESP_LOGE(TAG, "encoder init failed: %s", esp_err_to_name(enc_err));
    if (esp_err_t e = detail::power_init(); e != ESP_OK) ESP_LOGE(TAG, "battery ADC init failed: %s", esp_err_to_name(e));
    detail::sd_init();
    gpio_set_direction(board::BOOT_KEY_PIN, GPIO_MODE_INPUT);
    gpio_set_pull_mode(board::BOOT_KEY_PIN, GPIO_PULLUP_ONLY);
    return ESP_OK;
}

i2c_master_bus_handle_t i2c_bus() { return s_i2c; }
lv_display_t *display() { return s_disp; }
lv_indev_t *touch() { return s_touch; }
lv_indev_t *encoder() { return s_encoder; }

TouchPoint touch_raw() { return s_touch_raw; }
TouchMap touch_map() { return s_touch_map; }
void set_touch_map(const TouchMap &map) { s_touch_map = map; }

esp_err_t save_touch_map()
{
    nvs_handle_t h;
    ESP_RETURN_ON_ERROR(nvs_open(app::NVS_NAMESPACE, NVS_READWRITE, &h), TAG, "touch map");
    esp_err_t err = nvs_set_blob(h, TOUCH_MAP_KEY, &s_touch_map, sizeof s_touch_map);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

bool boot_key() { return gpio_get_level(board::BOOT_KEY_PIN) == 0; }

void set_backlight(int percent)
{
    s_backlight = std::clamp(percent, 0, 100);
    ledc_set_duty(BL_MODE, BL_CHANNEL, s_backlight * BL_MAX_DUTY / 100);
    ledc_update_duty(BL_MODE, BL_CHANNEL);
}
void set_brightness(int level) { set_backlight(app::MIN_BACKLIGHT + std::clamp(level, 0, 100) * (100 - app::MIN_BACKLIGHT) / 100); }
int backlight() { return s_backlight; }

bool lock(uint32_t timeout_ms) { return lvgl_port_lock(timeout_ms); }
void unlock() { lvgl_port_unlock(); }

}  // namespace bsp
