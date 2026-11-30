/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_TYPES_H
#define STMINI_HAL_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
	STMINI_OK = 0,
	STMINI_ERROR_INVALID_CONFIGURATION,
	STMINI_ERROR_UNSUPPORTED,
	STMINI_ERROR_RESOURCE_BUSY,
	STMINI_ERROR_TIMEOUT,
	STMINI_ERROR_CANCELLED,
	STMINI_ERROR_IO,
	STMINI_ERROR_NACK,
	STMINI_ERROR_ARBITRATION_LOST,
	STMINI_ERROR_OVERFLOW,
	STMINI_ERROR_PROTOCOL,
	STMINI_ERROR_NOT_INITIALIZED
} stmini_status_t;
const char* stmini_status_string(stmini_status_t status);

typedef uint16_t stmini_pin_t;
#define STMINI_PIN_NONE ((stmini_pin_t)UINT16_MAX)
/* Port number A=0, B=1, ...; package availability is checked by the device. */
#define STMINI_PIN(port, index) ((stmini_pin_t)(((port) << 4u) | (index)))
struct stmini_uart_descriptor;
struct stmini_i2c_descriptor;
struct stmini_dma_descriptor;
struct stmini_dac_descriptor;
struct stmini_comparator_descriptor;
struct stmini_rcc_descriptor;
typedef const struct stmini_uart_descriptor* stmini_uart_instance_t;
typedef const struct stmini_i2c_descriptor* stmini_i2c_instance_t;
typedef const struct stmini_dma_descriptor* stmini_dma_channel_instance_t;
typedef const struct stmini_dac_descriptor* stmini_dac_channel_instance_t;
typedef const struct stmini_comparator_descriptor* stmini_comparator_instance_t;
typedef const struct stmini_rcc_descriptor* stmini_rcc_instance_t;

#endif
