/* C11 peripheral example; compile against the selected embac device. */
#include "common.h"

embac_status_t example_uart_open_blocking(
    const example_uart_settings_t* settings, embac_uart_t* uart) {
	embac_uart_config_t config = example_uart_config(settings);
	embac_uart_with_mode(&config, EMBAC_UART_MODE_BLOCKING);
	return embac_uart_build(&config, uart);
}

/* A complete blocking session. Each operation has its own total timeout.
 * Byte counts remain available on timeout/error; no protocol is assumed. */
embac_status_t example_uart_blocking_exchange(
    embac_uart_t* uart, const example_uart_settings_t* settings,
    const uint8_t* tx_data, size_t tx_length, uint8_t* rx_data,
    size_t rx_length, size_t* written, size_t* received,
    uint32_t write_timeout_ms, uint32_t read_timeout_ms) {
	*written = 0u;
	*received = 0u;

	embac_status_t status = example_uart_open_blocking(settings, uart);
	if (status != EMBAC_OK) {
		return status;
	}

	status = embac_uart_write_blocking(uart, tx_data, tx_length, written,
	                                    write_timeout_ms);
	if (status == EMBAC_OK) {
		status = embac_uart_read_blocking(uart, rx_data, rx_length, received,
		                                   read_timeout_ms);
	}

	embac_status_t cleanup_status = embac_uart_deinit(uart);
	return cleanup_status != EMBAC_OK ? cleanup_status : status;
}
