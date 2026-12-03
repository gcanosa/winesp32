// Power telemetry. The board has a battery voltage divider on an ADC pin but no charger status line, so
// "charging" can't be detected. Until board::BATTERY_FITTED is set we always report External 5V.
#include "board_config.h"
#include "bsp.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "internal.h"

namespace bsp {
namespace {
const char *TAG = "power";
adc_oneshot_unit_handle_t s_adc;
adc_cali_handle_t s_cali;
adc_channel_t s_chan;

// Resting 1S LiPo voltage -> state of charge. Rough, but fine for a 4-bar icon.
constexpr float LIPO_V[] = {3.30f, 3.50f, 3.60f, 3.70f, 3.80f, 3.90f, 4.00f, 4.10f, 4.20f};
constexpr int LIPO_PCT[] = {0, 10, 20, 35, 50, 65, 80, 90, 100};
constexpr int lipo_percent(float v)
{
    if (v <= LIPO_V[0]) return 0;
    for (int i = 1; i < 9; i++)
        if (v <= LIPO_V[i])
            return LIPO_PCT[i - 1] + int((v - LIPO_V[i - 1]) / (LIPO_V[i] - LIPO_V[i - 1]) * (LIPO_PCT[i] - LIPO_PCT[i - 1]));
    return 100;
}
static_assert(lipo_percent(3.0f) == 0 && lipo_percent(3.75f) == 42 && lipo_percent(4.2f) == 100 && lipo_percent(4.35f) == 100);
}  // namespace

namespace detail {
esp_err_t power_init()
{
    adc_unit_t unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_io_to_channel(board::BATTERY_ADC_PIN, &unit, &s_chan), TAG, "pin is not an ADC pin");
    adc_oneshot_unit_init_cfg_t unit_cfg = {};
    unit_cfg.unit_id = unit;
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_cfg, &s_adc), TAG, "ADC unit");
    adc_oneshot_chan_cfg_t chan_cfg = {};
    chan_cfg.atten = ADC_ATTEN_DB_12;  // ~0..3.1 V at the pin
    chan_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc, s_chan, &chan_cfg), TAG, "ADC channel");
    adc_cali_curve_fitting_config_t cali_cfg = {};
    cali_cfg.unit_id = unit;
    cali_cfg.chan = s_chan;
    cali_cfg.atten = ADC_ATTEN_DB_12;
    cali_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    return adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali);
}
}  // namespace detail

PowerStatus power_status()
{
    float volts = 0;
    if (s_adc && s_cali) {
        int sum = 0, mv = 0;
        for (int i = 0; i < 8; i++) {
            adc_oneshot_get_calibrated_result(s_adc, s_cali, s_chan, &mv);
            sum += mv;
        }
        volts = sum / 8000.0f * board::BATTERY_DIVIDER_RATIO;  // mean of 8 samples, mV -> V
    }
    if (!board::BATTERY_FITTED) return {PowerSource::External5V, false, -1, volts};
    return {PowerSource::Battery, false, lipo_percent(volts), volts};
}

}  // namespace bsp
