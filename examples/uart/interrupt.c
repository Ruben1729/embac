/* C11 peripheral example; compile against the selected embac device.
 * Combine with async.c for nonblocking reads/writes and IRQ dispatch. */
#include "common.h"

embac_status_t example_uart_open_interrupt(
    example_uart_async_t* context, const example_uart_settings_t* settings) {
	if (context->initialized) {
		return EMBAC_ERROR_RESOURCE_BUSY;
	}

	example_uart_async_prepare(context);
	embac_uart_config_t config = example_uart_config(settings);
	embac_uart_with_mode(&config, EMBAC_UART_MODE_INTERRUPT);
	embac_uart_with_interrupt_priority(&config, settings->interrupt_priority);

	embac_status_t status = embac_uart_build(&config, &context->uart);
	if (status == EMBAC_OK) {
		context->initialized = true;
	}
	return status;
}
