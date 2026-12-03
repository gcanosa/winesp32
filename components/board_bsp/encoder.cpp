// Rotary encoder: PCNT decodes the quadrature in hardware (4x, glitch-filtered), the switch is debounced in the
// LVGL read callback. LVGL itself turns a held press into LV_EVENT_LONG_PRESSED (app::ENCODER_LONG_PRESS_MS).
#include "app_config.h"
#include "board_config.h"
#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_check.h"
#include "bsp.h"
#include "internal.h"

namespace bsp::detail {
namespace {

const char *TAG = "encoder";
pcnt_unit_handle_t s_unit;
int s_last_detent;
int s_sw_raw = 1, s_sw_stable = 1;
bsp::EncoderFilter s_filter;

constexpr int LIMIT = 1000;  // counter wraps here; accum_count keeps the total going

// Floor division, so -1 count is detent -1 and not 0 (keeps CW/CCW symmetric around zero).
constexpr int floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static_assert(floor_div(7, 4) == 1 && floor_div(-1, 4) == -1 && floor_div(-4, 4) == -1 && floor_div(-5, 4) == -2);

void read_cb(lv_indev_t *, lv_indev_data_t *data)
{
    int count = 0;
    pcnt_unit_get_count(s_unit, &count);
    const int detent = floor_div(count, board::ENCODER_STEPS_PER_DETENT);
    const int diff = detent - s_last_detent;
    s_last_detent = detent;
    int steps = board::ENCODER_REVERSE ? -diff : diff;

    // Accept a switch level only after two equal reads in a row (one LVGL read period apart, ~33 ms).
    const int raw = gpio_get_level(board::ENCODER_SW_PIN);
    if (raw == s_sw_raw) s_sw_stable = raw;
    s_sw_raw = raw;
    bool pressed = s_sw_stable == 0;
    if (s_filter) s_filter(steps, pressed);
    data->enc_diff = static_cast<int16_t>(steps);
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

}  // namespace

esp_err_t encoder_init(lv_display_t *disp, lv_indev_t **out)
{
    pcnt_unit_config_t unit_cfg = {};
    unit_cfg.low_limit = -LIMIT;
    unit_cfg.high_limit = LIMIT;
    unit_cfg.flags.accum_count = 1;
    ESP_RETURN_ON_ERROR(pcnt_new_unit(&unit_cfg, &s_unit), TAG, "unit");
    pcnt_glitch_filter_config_t filter = {.max_glitch_ns = 1000};
    ESP_RETURN_ON_ERROR(pcnt_unit_set_glitch_filter(s_unit, &filter), TAG, "filter");

    // Two channels, each counting edges of one line gated by the other: full 4x quadrature decoding.
    pcnt_chan_config_t a_cfg = {};
    a_cfg.edge_gpio_num = board::ENCODER_CLK_PIN;
    a_cfg.level_gpio_num = board::ENCODER_DT_PIN;
    pcnt_channel_handle_t a;
    ESP_RETURN_ON_ERROR(pcnt_new_channel(s_unit, &a_cfg, &a), TAG, "channel A");
    pcnt_chan_config_t b_cfg = {};
    b_cfg.edge_gpio_num = board::ENCODER_DT_PIN;
    b_cfg.level_gpio_num = board::ENCODER_CLK_PIN;
    pcnt_channel_handle_t b;
    ESP_RETURN_ON_ERROR(pcnt_new_channel(s_unit, &b_cfg, &b), TAG, "channel B");
    pcnt_channel_set_edge_action(a, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
    pcnt_channel_set_level_action(a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    pcnt_channel_set_edge_action(b, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
    pcnt_channel_set_level_action(b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(s_unit, LIMIT), TAG, "watch high");
    ESP_RETURN_ON_ERROR(pcnt_unit_add_watch_point(s_unit, -LIMIT), TAG, "watch low");

    if (board::ENCODER_USE_INTERNAL_PULLUPS) {
        gpio_pullup_en(board::ENCODER_CLK_PIN);
        gpio_pullup_en(board::ENCODER_DT_PIN);
    }
    gpio_config_t sw = {};
    sw.pin_bit_mask = 1ULL << board::ENCODER_SW_PIN;
    sw.mode = GPIO_MODE_INPUT;
    sw.pull_up_en = board::ENCODER_USE_INTERNAL_PULLUPS ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
    ESP_RETURN_ON_ERROR(gpio_config(&sw), TAG, "switch GPIO");

    ESP_RETURN_ON_ERROR(pcnt_unit_enable(s_unit), TAG, "enable");
    ESP_RETURN_ON_ERROR(pcnt_unit_clear_count(s_unit), TAG, "clear");
    ESP_RETURN_ON_ERROR(pcnt_unit_start(s_unit), TAG, "start");

    lv_indev_t *indev = lv_indev_create();  // caller holds the LVGL lock
    lv_indev_set_type(indev, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(indev, read_cb);
    lv_indev_set_display(indev, disp);
    lv_indev_set_long_press_time(indev, app::ENCODER_LONG_PRESS_MS);
    *out = indev;
    return ESP_OK;
}

}  // namespace bsp::detail

void bsp::set_encoder_filter(EncoderFilter filter) { detail::s_filter = filter; }
