/* C11 peripheral example; compile against the selected embac device. */
#ifndef EMBAC_EXAMPLE_UART_COMMON_H
#define EMBAC_EXAMPLE_UART_COMMON_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <embac/hal/uart.h>

typedef struct {
	embac_uart_instance_t instance;
	embac_pin_t tx_pin;
	embac_pin_t rx_pin;
	const embac_clocks_t* clocks;
	uint32_t baudrate;
	uint8_t interrupt_priority;
} example_uart_settings_t;

/* Configuration only. Each mode example adds its execution settings. */
static inline embac_uart_config_t example_uart_config(
    const example_uart_settings_t* settings) {
	embac_uart_config_t config = embac_uart_config(settings->instance);
	embac_uart_with_clocks(&config, settings->clocks);
	embac_uart_with_tx_pin(&config, settings->tx_pin);
	embac_uart_with_rx_pin(&config, settings->rx_pin);
	embac_uart_with_baudrate(&config, settings->baudrate);
	embac_uart_with_data_bits(&config, EMBAC_UART_DATA_BITS_8);
	embac_uart_with_parity(&config, EMBAC_UART_PARITY_NONE);
	embac_uart_with_stop_bits(&config, EMBAC_UART_STOP_BITS_1);
	embac_uart_with_flow_control(&config, EMBAC_UART_FLOW_CONTROL_NONE);
	return config;
}

typedef struct {
	embac_status_t status;
	size_t transferred;
} example_uart_result_t;

typedef struct {
	atomic_bool done; /* Published by callback; acquired by foreground. */
	bool pending;     /* Accessed by the single foreground owner only. */
	example_uart_result_t result;
} example_uart_completion_t;

/* Zero-initialize before first open; keep at a stable address until close. */
typedef struct {
	embac_uart_t uart;
	example_uart_completion_t tx;
	example_uart_completion_t rx;
	bool initialized;
} example_uart_async_t;

embac_status_t example_uart_open_blocking(
    const example_uart_settings_t* settings, embac_uart_t* uart);

embac_status_t example_uart_blocking_exchange(
    embac_uart_t* uart, const example_uart_settings_t* settings,
    const uint8_t* tx_data, size_t tx_length, uint8_t* rx_data,
    size_t rx_length, size_t* written, size_t* received,
    uint32_t write_timeout_ms, uint32_t read_timeout_ms);

embac_status_t example_uart_open_interrupt(
    example_uart_async_t* context, const example_uart_settings_t* settings);

/* Used by mode initialization only, before any transfer/IRQ can use context. */
void example_uart_async_prepare(example_uart_async_t* context);

embac_status_t example_uart_start_write(example_uart_async_t* context,
                                         const uint8_t* data, size_t length);

embac_status_t example_uart_start_read(example_uart_async_t* context,
                                        uint8_t* data, size_t length);

/* False means no result yet; true consumes one result, including any error. */
bool example_uart_take_tx_result(example_uart_async_t* context,
                                 example_uart_result_t* result);

bool example_uart_take_rx_result(example_uart_async_t* context,
                                 example_uart_result_t* result);

/* The selected UART vector forwards here in interrupt AND DMA modes. */
void example_uart_irq(example_uart_async_t* context);

/* Cancel/quiesce first; on failure retain the context and all borrowed buffers.
 */
embac_status_t example_uart_async_close(example_uart_async_t* context,
                                         uint32_t abort_timeout_ms);

#endif
