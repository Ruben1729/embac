/* C11 peripheral example; compile against the selected stmini device.
 * Compose independent DMA channels with the ordinary UART interface. */
#include "dma.h"

stmini_status_t example_uart_dma_open(example_uart_dma_t* context,
                                      const example_uart_settings_t* settings,
                                      stmini_dma_channel_instance_t tx_instance,
                                      stmini_dma_channel_instance_t rx_instance,
                                      stmini_dma_priority_t dma_priority,
                                      uint8_t dma_interrupt_priority) {
	if (context->async.initialized || context->tx_dma_initialized ||
	    context->rx_dma_initialized) {
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	example_uart_async_prepare(&context->async);

	stmini_status_t status = example_dma_channel_open(
	    tx_instance, dma_priority, dma_interrupt_priority, &context->tx_dma);
	if (status != STMINI_OK) {
		return status;
	}
	context->tx_dma_initialized = true;

	status = example_dma_channel_open(rx_instance, dma_priority,
	                                  dma_interrupt_priority, &context->rx_dma);
	if (status != STMINI_OK) {
		goto fail;
	}
	context->rx_dma_initialized = true;

	stmini_uart_config_t config = example_uart_config(settings);
	stmini_uart_with_mode(&config, STMINI_UART_MODE_DMA);
	stmini_uart_with_interrupt_priority(&config, settings->interrupt_priority);
	stmini_uart_with_tx_dma(&config, &context->tx_dma);
	stmini_uart_with_rx_dma(&config, &context->rx_dma);

	status = stmini_uart_build(&config, &context->async.uart);
	if (status != STMINI_OK) {
		goto fail;
	}
	context->async.initialized = true;
	return STMINI_OK;

fail: {
	/* No transfer has started. Release only successfully initialized handles.
	 * If cleanup fails, retain this context and retry close before reuse. */
	stmini_status_t cleanup_status = example_uart_dma_close(context, 0u);
	return cleanup_status != STMINI_OK ? cleanup_status : status;
}
}

stmini_status_t example_uart_dma_close(example_uart_dma_t* context,
                                       uint32_t abort_timeout_ms) {
	/* Stop all peripheral activity before releasing borrowed DMA channels. */
	stmini_status_t status = example_uart_async_close(&context->async,
	                                                  abort_timeout_ms);
	if (status != STMINI_OK) {
		return status;
	}

	if (context->rx_dma_initialized) {
		status = stmini_dma_channel_deinit(&context->rx_dma);
		if (status != STMINI_OK) {
			return status;
		}
		context->rx_dma_initialized = false;
	}
	if (context->tx_dma_initialized) {
		status = stmini_dma_channel_deinit(&context->tx_dma);
		if (status != STMINI_OK) {
			return status;
		}
		context->tx_dma_initialized = false;
	}
	return STMINI_OK;
}

void example_uart_tx_dma_irq(example_uart_dma_t* context) {
	stmini_dma_channel_on_irq(&context->tx_dma);
}

void example_uart_rx_dma_irq(example_uart_dma_t* context) {
	stmini_dma_channel_on_irq(&context->rx_dma);
}

/* Reads/writes use example_uart_start_read/write(&context->async, ...),
 * exactly as interrupt mode does. UART's IRQ vector must also call
 * example_uart_irq(&context->async), for final TX completion and errors. */
