/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_TYPES_H
#define EMBAC_HAL_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
	EMBAC_OK = 0,
	EMBAC_ERROR_INVALID_CONFIGURATION,
	EMBAC_ERROR_UNSUPPORTED,
	EMBAC_ERROR_RESOURCE_BUSY,
	EMBAC_ERROR_TIMEOUT,
	EMBAC_ERROR_CANCELLED,
	EMBAC_ERROR_IO,
	EMBAC_ERROR_NACK,
	EMBAC_ERROR_ARBITRATION_LOST,
	EMBAC_ERROR_OVERFLOW,
	EMBAC_ERROR_PROTOCOL,
	EMBAC_ERROR_NOT_INITIALIZED
} embac_status_t;
const char* embac_status_string(embac_status_t status);

typedef uint16_t embac_pin_t;
#define EMBAC_PIN_NONE ((embac_pin_t)UINT16_MAX)
/* Port number (e.g. STM32 A=0..H=7, nRF P0=0..P3=3) and 5-bit pin index
 * (0..31); package availability is checked by the device. */
#define EMBAC_PIN(port, index) \
	((embac_pin_t)((((uint16_t)(port)) << 5u) | ((uint16_t)(index) & 31u)))
#define EMBAC_PIN_PORT(pin) ((unsigned)((pin) >> 5u))
#define EMBAC_PIN_INDEX(pin) ((unsigned)((pin) & 31u))
struct embac_uart_descriptor;
struct embac_i2c_descriptor;
struct embac_dma_descriptor;
struct embac_dac_descriptor;
struct embac_comparator_descriptor;
struct embac_clocks_descriptor;
struct embac_spi_descriptor;
struct embac_pwm_descriptor;
struct embac_adc_descriptor;
struct embac_wdt_descriptor;
struct embac_flash_descriptor;
typedef const struct embac_uart_descriptor* embac_uart_instance_t;
typedef const struct embac_i2c_descriptor* embac_i2c_instance_t;
typedef const struct embac_dma_descriptor* embac_dma_channel_instance_t;
typedef const struct embac_dac_descriptor* embac_dac_channel_instance_t;
typedef const struct embac_comparator_descriptor* embac_comparator_instance_t;
typedef const struct embac_clocks_descriptor* embac_clocks_instance_t;
typedef embac_clocks_instance_t embac_rcc_instance_t;
typedef const struct embac_spi_descriptor* embac_spi_instance_t;
typedef const struct embac_pwm_descriptor* embac_pwm_instance_t;
typedef const struct embac_adc_descriptor* embac_adc_instance_t;
typedef const struct embac_wdt_descriptor* embac_wdt_instance_t;
typedef const struct embac_flash_descriptor* embac_flash_instance_t;

#endif
