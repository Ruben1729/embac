/* C11 peripheral example; compile against the selected stmini device.
 * Combine with async.c for nonblocking reads/writes and IRQ dispatch. */
#include "common.h"

stmini_status_t example_uart_open_interrupt(
    example_uart_async_t* context, const example_uart_settings_t* settings) {
	if (context->initialized) {
		return STMINI_ERROR_RESOURCE_BUSY;
	}

	example_uart_async_prepare(context);
	stmini_uart_config_t config = example_uart_config(settings);
	stmini_uart_with_mode(&config, STMINI_UART_MODE_INTERRUPT);
	stmini_uart_with_interrupt_priority(&config, settings->interrupt_priority);

	stmini_status_t status = stmini_uart_build(&config, &context->uart);
	if (status == STMINI_OK) {
		context->initialized = true;
	}
	return status;
}
