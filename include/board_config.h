#pragma once
// Board wiring for the ES3C40P "4.0inch IPS ESP32-S3 Display" (ESP32-S3-N16R8, ST7796S, FT6336, ES8311).
// Every GPIO the firmware touches is defined here and nowhere else.
// Source: https://www.lcdwiki.com/4.0inch_ESP32-S3_Display pin table. Lines marked VERIFY are not
// stated explicitly there; check them against your board's schematic/silkscreen.
//
// Reserved, never reuse: IO19/IO20 (USB D-/D+), IO26..IO32 (flash), IO33..IO37 (octal PSRAM).
// Strapping pins in use: IO0 (BOOT key), IO3 (encoder), IO45 (backlight), IO46 (LCD DC). They are safe as
// wired, but nothing external may pull them to a fixed level during reset.

#include "driver/gpio.h"
#include "driver/i2c_types.h"
#include "driver/spi_common.h"

namespace board {

// ---------------------------------------------------------------- LCD: ST7796S, 4-wire SPI
inline constexpr spi_host_device_t LCD_SPI_HOST = SPI2_HOST;
inline constexpr gpio_num_t LCD_CS_PIN   = GPIO_NUM_10;  // active low
inline constexpr gpio_num_t LCD_DC_PIN   = GPIO_NUM_46;  // high = data, low = command (strapping pin)
inline constexpr gpio_num_t LCD_SCLK_PIN = GPIO_NUM_12;
inline constexpr gpio_num_t LCD_MOSI_PIN = GPIO_NUM_11;
inline constexpr gpio_num_t LCD_MISO_PIN = GPIO_NUM_13;
inline constexpr gpio_num_t LCD_RST_PIN  = GPIO_NUM_NC;  // tied to the chip's EN reset line, not a GPIO
inline constexpr gpio_num_t LCD_BL_PIN   = GPIO_NUM_45;  // high = on; LEDC PWM (strapping pin)
inline constexpr bool LCD_BL_ACTIVE_HIGH = true;
inline constexpr int LCD_SPI_CLOCK_HZ    = 40 * 1000 * 1000;  // ST7796S is rated ~40 MHz; try 80 MHz later
inline constexpr int LCD_H_RES = 480;   // landscape, after swap_xy
inline constexpr int LCD_V_RES = 320;
// Panel is natively 320x480 portrait. VERIFY orientation on first boot and flip mirror flags if needed.
inline constexpr bool LCD_SWAP_XY  = true;
inline constexpr bool LCD_MIRROR_X = true;
inline constexpr bool LCD_MIRROR_Y = true;   // checked on hardware 2026-12-04
inline constexpr bool LCD_INVERT_COLOR = true;  // IPS panels usually need inversion; VERIFY
inline constexpr bool LCD_BGR_ORDER    = true;  // VERIFY: swap if red and blue come out swapped

// ---------------------------------------------------------------- shared I2C bus: touch + audio codec
// The board has one I2C bus. The 4-pin "IIC" expansion header exposes it too, so IO15/IO16 are NOT free.
inline constexpr i2c_port_num_t I2C_PORT = I2C_NUM_0;
inline constexpr gpio_num_t I2C_SDA_PIN  = GPIO_NUM_16;
inline constexpr gpio_num_t I2C_SCL_PIN  = GPIO_NUM_15;
inline constexpr uint32_t I2C_CLOCK_HZ   = 400 * 1000;

// ---------------------------------------------------------------- touch: FT6336 (FT5x06 family driver)
inline constexpr gpio_num_t TOUCH_RST_PIN = GPIO_NUM_18;  // active low
// The wiki puts the touch INT on IO17, but used as an interrupt it fired constantly (no pull-up: the line floats):
// the ISR -> event group -> timer task path took ~60% of a core and every edge woke LVGL for an I2C touch read on the
// bus the codec shares (measured 2026-12-05). NC = LVGL polls the touch on its 33 ms input timer instead (~1%).
inline constexpr gpio_num_t TOUCH_INT_PIN = GPIO_NUM_NC;  // IO17 per the wiki, low while touched
// Deep sleep ("power off", bsp::deep_sleep) wakes on this line going low (RTC pull-up on): a tap, if the FT6336 drives it
// while idle in monitor mode. VERIFY on the board; the knob press (ENCODER_SW_PIN) and the BOOT key wake it too.
inline constexpr gpio_num_t TOUCH_WAKE_PIN = GPIO_NUM_17;
inline constexpr uint8_t TOUCH_I2C_ADDR   = 0x38;         // FT6336 default
// Touch reports in the panel's native portrait frame: screen x = 480 - raw y, screen y = raw x (corner test 2026-12-05).
inline constexpr bool TOUCH_SWAP_XY  = true;
inline constexpr bool TOUCH_MIRROR_X = false;
inline constexpr bool TOUCH_MIRROR_Y = true;
// Taps read about 7% too far from the vertical centre (the top row reports y=0, the bottom row y=319), which made the
// bottom buttons hard to hit; screen y is scaled back toward the centre by this percentage (taps logged 2026-12-05).
inline constexpr int TOUCH_Y_SCALE_PCT = 93;

// ---------------------------------------------------------------- MicroSD: SDMMC 4-bit
inline constexpr gpio_num_t SD_CLK_PIN = GPIO_NUM_38;
inline constexpr gpio_num_t SD_CMD_PIN = GPIO_NUM_40;
// The pin table lists data lines as "IO39/41/48/47" without saying which is which. VERIFY this order.
inline constexpr gpio_num_t SD_D0_PIN  = GPIO_NUM_39;
inline constexpr gpio_num_t SD_D1_PIN  = GPIO_NUM_41;
inline constexpr gpio_num_t SD_D2_PIN  = GPIO_NUM_48;
inline constexpr gpio_num_t SD_D3_PIN  = GPIO_NUM_47;
inline constexpr int SD_BUS_WIDTH = 4;  // drop to 1 if the D1..D3 mapping is wrong; then only D0 is used

// ---------------------------------------------------------------- audio output
// Stage 1 (onboard): ES8311 codec on I2S, configured over the shared I2C bus, feeding an FM8002E mono amp.
inline constexpr gpio_num_t I2S_MCLK_PIN = GPIO_NUM_4;   // ES8311 needs MCLK
inline constexpr gpio_num_t I2S_BCLK_PIN = GPIO_NUM_5;
inline constexpr gpio_num_t I2S_LRC_PIN  = GPIO_NUM_7;
inline constexpr gpio_num_t I2S_DOUT_PIN = GPIO_NUM_8;   // ESP32 -> codec DSDIN. The vendor table swaps IO6/IO8 (named from the codec side); IO8 checked by ear
inline constexpr gpio_num_t I2S_DIN_PIN  = GPIO_NUM_6;   // codec ASDOUT -> ESP32 (onboard mic; unused for now)
inline constexpr uint8_t ES8311_I2C_ADDR = 0x18;         // CE pin low; VERIFY (0x19 if CE is high)
inline constexpr gpio_num_t AMP_ENABLE_PIN = GPIO_NUM_1; // FM8002E shutdown control
inline constexpr bool AMP_ENABLE_ACTIVE_LOW = true;      // low = amp on, high = amp off

// Stage 2/3 (external stereo I2S: 2x MAX98357A or PCM5102A). Needs 3 free pins. With the encoder on IO2/3/14
// only IO21 is left, so this uses the UART0 header pins too. That works because the console runs on
// USB Serial/JTAG; leave the UART header unconnected when external I2S is in use.
inline constexpr gpio_num_t EXT_I2S_BCLK_PIN = GPIO_NUM_21;
inline constexpr gpio_num_t EXT_I2S_LRC_PIN  = GPIO_NUM_43;  // UART0 TXD on the header
inline constexpr gpio_num_t EXT_I2S_DOUT_PIN = GPIO_NUM_44;  // UART0 RXD on the header
inline constexpr gpio_num_t EXT_AMP_ENABLE_PIN = GPIO_NUM_NC; // MAX98357A SD pin, if wired
inline constexpr bool EXT_AMP_ENABLE_ACTIVE_LOW = false;

// ---------------------------------------------------------------- rotary encoder (3.3 V only)
inline constexpr gpio_num_t ENCODER_CLK_PIN = GPIO_NUM_2;
inline constexpr gpio_num_t ENCODER_DT_PIN  = GPIO_NUM_3;   // strapping pin (JTAG select), harmless unless eFuse-configured
inline constexpr gpio_num_t ENCODER_SW_PIN  = GPIO_NUM_14;  // to GND when pressed
inline constexpr bool ENCODER_USE_INTERNAL_PULLUPS = true;
inline constexpr bool ENCODER_REVERSE = false;              // flip if clockwise turns the wrong way
inline constexpr int ENCODER_STEPS_PER_DETENT = 4;         // quadrature edges per click; some modules give 2 (VERIFY)

// ---------------------------------------------------------------- power
inline constexpr gpio_num_t BATTERY_ADC_PIN = GPIO_NUM_9;   // ADC1 channel 8
// Divider ratio between battery and ADC pin. Not documented; 2.0 is the usual 100k/100k. VERIFY with a meter.
inline constexpr float BATTERY_DIVIDER_RATIO = 2.0f;
inline constexpr gpio_num_t CHARGE_STATUS_PIN = GPIO_NUM_NC; // TP4054 CHRG is not routed to a GPIO on this board
// No LiPo yet: always report External 5V (an unconnected BAT pin reads noise). Set true once the cell is fitted.
inline constexpr bool BATTERY_FITTED = false;

// ---------------------------------------------------------------- misc
inline constexpr gpio_num_t RGB_LED_PIN  = GPIO_NUM_42;  // WS2812B, single wire
inline constexpr gpio_num_t BOOT_KEY_PIN = GPIO_NUM_0;

}  // namespace board
