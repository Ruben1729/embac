#ifndef EMBAC_DEVICE_DEFS_H
#define EMBAC_DEVICE_DEFS_H
#include <embac/hal/types.h>

/* nRF54LM20A application core peripheral descriptors. */
extern const struct embac_clocks_descriptor embac_device_clocks;
#define EMBAC_CLOCKS (&embac_device_clocks)

extern const struct embac_uart_descriptor embac_device_uarte00;
#define EMBAC_UARTE00 (&embac_device_uarte00)
extern const struct embac_uart_descriptor embac_device_uarte20;
#define EMBAC_UARTE20 (&embac_device_uarte20)
extern const struct embac_uart_descriptor embac_device_uarte21;
#define EMBAC_UARTE21 (&embac_device_uarte21)
extern const struct embac_uart_descriptor embac_device_uarte22;
#define EMBAC_UARTE22 (&embac_device_uarte22)
extern const struct embac_uart_descriptor embac_device_uarte30;
#define EMBAC_UARTE30 (&embac_device_uarte30)

/* Shared serial instances: TWIM/TWIS20..30 share hardware slots with
 * UARTE20..30; embac enforces mutual exclusion at build() time. */
extern const struct embac_i2c_descriptor embac_device_twi20;
#define EMBAC_TWIM20 (&embac_device_twi20)
#define EMBAC_I2C20 (&embac_device_twi20)
extern const struct embac_i2c_descriptor embac_device_twi21;
#define EMBAC_TWIM21 (&embac_device_twi21)
#define EMBAC_I2C21 (&embac_device_twi21)
extern const struct embac_i2c_descriptor embac_device_twi22;
#define EMBAC_TWIM22 (&embac_device_twi22)
#define EMBAC_I2C22 (&embac_device_twi22)
extern const struct embac_i2c_descriptor embac_device_twi30;
#define EMBAC_TWIM30 (&embac_device_twi30)
#define EMBAC_I2C30 (&embac_device_twi30)

extern const struct embac_spi_descriptor embac_device_spim00;
#define EMBAC_SPIM00 (&embac_device_spim00)
#define EMBAC_SPI00 (&embac_device_spim00)
extern const struct embac_spi_descriptor embac_device_spim20;
#define EMBAC_SPIM20 (&embac_device_spim20)
#define EMBAC_SPI20 (&embac_device_spim20)
extern const struct embac_spi_descriptor embac_device_spim21;
#define EMBAC_SPIM21 (&embac_device_spim21)
#define EMBAC_SPI21 (&embac_device_spim21)
extern const struct embac_spi_descriptor embac_device_spim22;
#define EMBAC_SPIM22 (&embac_device_spim22)
#define EMBAC_SPI22 (&embac_device_spim22)
extern const struct embac_spi_descriptor embac_device_spim30;
#define EMBAC_SPIM30 (&embac_device_spim30)
#define EMBAC_SPI30 (&embac_device_spim30)

extern const struct embac_pwm_descriptor embac_device_pwm20;
#define EMBAC_PWM20 (&embac_device_pwm20)
extern const struct embac_pwm_descriptor embac_device_pwm21;
#define EMBAC_PWM21 (&embac_device_pwm21)

extern const struct embac_adc_descriptor embac_device_saadc;
#define EMBAC_SAADC (&embac_device_saadc)
#define EMBAC_ADC0 (&embac_device_saadc)

extern const struct embac_wdt_descriptor embac_device_wdt30;
#define EMBAC_WDT30 (&embac_device_wdt30)
#define EMBAC_WDT0 (&embac_device_wdt30)

extern const struct embac_flash_descriptor embac_device_rram;
#define EMBAC_RRAM (&embac_device_rram)
#define EMBAC_FLASH0 (&embac_device_rram)

/* GPIO pins across P0 (low-power), P1 (peripheral), P2 (MCU), P3 (peripheral).
 */
#define EMBAC_PIN_P0_00 EMBAC_PIN(0u, 0u)
#define EMBAC_PIN_P0_01 EMBAC_PIN(0u, 1u)
#define EMBAC_PIN_P0_02 EMBAC_PIN(0u, 2u)
#define EMBAC_PIN_P0_03 EMBAC_PIN(0u, 3u)
#define EMBAC_PIN_P0_04 EMBAC_PIN(0u, 4u)
#define EMBAC_PIN_P0_05 EMBAC_PIN(0u, 5u)
#define EMBAC_PIN_P0_06 EMBAC_PIN(0u, 6u)
#define EMBAC_PIN_P0_07 EMBAC_PIN(0u, 7u)

#define EMBAC_PIN_P1_00 EMBAC_PIN(1u, 0u)
#define EMBAC_PIN_P1_01 EMBAC_PIN(1u, 1u)
#define EMBAC_PIN_P1_02 EMBAC_PIN(1u, 2u)
#define EMBAC_PIN_P1_03 EMBAC_PIN(1u, 3u)
#define EMBAC_PIN_P1_04 EMBAC_PIN(1u, 4u)
#define EMBAC_PIN_P1_05 EMBAC_PIN(1u, 5u)
#define EMBAC_PIN_P1_06 EMBAC_PIN(1u, 6u)
#define EMBAC_PIN_P1_07 EMBAC_PIN(1u, 7u)
#define EMBAC_PIN_P1_08 EMBAC_PIN(1u, 8u)
#define EMBAC_PIN_P1_09 EMBAC_PIN(1u, 9u)
#define EMBAC_PIN_P1_10 EMBAC_PIN(1u, 10u)
#define EMBAC_PIN_P1_11 EMBAC_PIN(1u, 11u)
#define EMBAC_PIN_P1_12 EMBAC_PIN(1u, 12u)
#define EMBAC_PIN_P1_13 EMBAC_PIN(1u, 13u)
#define EMBAC_PIN_P1_14 EMBAC_PIN(1u, 14u)
#define EMBAC_PIN_P1_15 EMBAC_PIN(1u, 15u)
#define EMBAC_PIN_P1_16 EMBAC_PIN(1u, 16u)
#define EMBAC_PIN_P1_17 EMBAC_PIN(1u, 17u)
#define EMBAC_PIN_P1_18 EMBAC_PIN(1u, 18u)
#define EMBAC_PIN_P1_19 EMBAC_PIN(1u, 19u)
#define EMBAC_PIN_P1_20 EMBAC_PIN(1u, 20u)
#define EMBAC_PIN_P1_21 EMBAC_PIN(1u, 21u)
#define EMBAC_PIN_P1_22 EMBAC_PIN(1u, 22u)
#define EMBAC_PIN_P1_23 EMBAC_PIN(1u, 23u)
#define EMBAC_PIN_P1_24 EMBAC_PIN(1u, 24u)
#define EMBAC_PIN_P1_25 EMBAC_PIN(1u, 25u)
#define EMBAC_PIN_P1_26 EMBAC_PIN(1u, 26u)
#define EMBAC_PIN_P1_27 EMBAC_PIN(1u, 27u)
#define EMBAC_PIN_P1_28 EMBAC_PIN(1u, 28u)
#define EMBAC_PIN_P1_29 EMBAC_PIN(1u, 29u)
#define EMBAC_PIN_P1_30 EMBAC_PIN(1u, 30u)
#define EMBAC_PIN_P1_31 EMBAC_PIN(1u, 31u)

#define EMBAC_PIN_P2_00 EMBAC_PIN(2u, 0u)
#define EMBAC_PIN_P2_01 EMBAC_PIN(2u, 1u)
#define EMBAC_PIN_P2_02 EMBAC_PIN(2u, 2u)
#define EMBAC_PIN_P2_03 EMBAC_PIN(2u, 3u)
#define EMBAC_PIN_P2_04 EMBAC_PIN(2u, 4u)
#define EMBAC_PIN_P2_05 EMBAC_PIN(2u, 5u)
#define EMBAC_PIN_P2_06 EMBAC_PIN(2u, 6u)
#define EMBAC_PIN_P2_07 EMBAC_PIN(2u, 7u)
#define EMBAC_PIN_P2_08 EMBAC_PIN(2u, 8u)
#define EMBAC_PIN_P2_09 EMBAC_PIN(2u, 9u)
#define EMBAC_PIN_P2_10 EMBAC_PIN(2u, 10u)
#define EMBAC_PIN_P2_11 EMBAC_PIN(2u, 11u)

#define EMBAC_PIN_P3_00 EMBAC_PIN(3u, 0u)
#define EMBAC_PIN_P3_01 EMBAC_PIN(3u, 1u)
#define EMBAC_PIN_P3_02 EMBAC_PIN(3u, 2u)
#define EMBAC_PIN_P3_03 EMBAC_PIN(3u, 3u)
#define EMBAC_PIN_P3_04 EMBAC_PIN(3u, 4u)
#define EMBAC_PIN_P3_05 EMBAC_PIN(3u, 5u)
#define EMBAC_PIN_P3_06 EMBAC_PIN(3u, 6u)
#define EMBAC_PIN_P3_07 EMBAC_PIN(3u, 7u)
#define EMBAC_PIN_P3_08 EMBAC_PIN(3u, 8u)
#define EMBAC_PIN_P3_09 EMBAC_PIN(3u, 9u)
#define EMBAC_PIN_P3_10 EMBAC_PIN(3u, 10u)
#define EMBAC_PIN_P3_11 EMBAC_PIN(3u, 11u)
#define EMBAC_PIN_P3_12 EMBAC_PIN(3u, 12u)
#define EMBAC_PIN_P3_13 EMBAC_PIN(3u, 13u)
#define EMBAC_PIN_P3_14 EMBAC_PIN(3u, 14u)
#define EMBAC_PIN_P3_15 EMBAC_PIN(3u, 15u)
#endif
