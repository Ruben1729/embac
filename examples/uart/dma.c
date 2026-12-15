/* C11 peripheral example; compile against the selected embac device.
 * Compose independent DMA channels with the ordinary UART interface. */
#include "dma.h"

embac_status_t example_uart_dma_open(example_uart_dma_t* context,
                                      const example_uart_settings_t* settings,
                                      embac_dma_channel_instance_t tx_instance,
                                      embac_dma_channel_instance_t rx_instance,
                                      embac_dma_priority_t dma_priority,
                                      uint8_t dma_interrupt_priority) {
	if (context->async.initialized || context->tx_dma_initialized ||
	    context->rx_dma_initialized) {
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	example_uart_async_prepare(&context->async);

	embac_status_t status = example_dma_channel_open(
	    tx_instance, dma_priority, dma_interrupt_priority, &context->tx_dma);
	if (status != EMBAC_OK) {
		return status;
	}
	context->tx_dma_initialized = true;

	status = example_dma_channel_open(rx_instance, dma_priority,
	                                  dma_interrupt_priority, &context->rx_dma);
	if (status != EMBAC_OK) {
		goto fail;
	}
	context->rx_dma_initialized = true;

	embac_uart_config_t config = example_uart_config(settings);
	embac_uart_with_mode(&config, EMBAC_UART_MODE_DMA);
	embac_uart_with_interrupt_priority(&config, settings->interrupt_priority);
	embac_uart_with_tx_dma(&config, &context->tx_dma);
	embac_uart_with_rx_dma(&config, &context->rx_dma);

	status = embac_uart_build(&config, &context->async.uart);
	if (status != EMBAC_OK) {
		goto fail;
	}
	context->async.initialized = true;
	return EMBAC_OK;

fail: {
	/* No transfer has started. Release only successfully initialized handles.
	 * If cleanup fails, retain this context and retry close before reuse. */
	embac_status_t cleanup_status = example_uart_dma_close(context, 0u);
	return cleanup_status != EMBAC_OK ? cleanup_status : status;
}
}

embac_status_t example_uart_dma_close(example_uart_dma_t* context,
                                       uint32_t abort_timeout_ms) {
	/* Stop all peripheral activity before releasing borrowed DMA channels. */
	embac_status_t status = example_uart_async_close(&context->async,
	                                                  abort_timeout_ms);
	if (status != EMBAC_OK) {
		return status;
	}

	if (context->rx_dma_initialized) {
		status = embac_dma_channel_deinit(&context->rx_dma);
		if (status != EMBAC_OK) {
			return status;
		}
		context->rx_dma_initialized = false;
	}
	if (context->tx_dma_initialized) {
		status = embac_dma_channel_deinit(&context->tx_dma);
		if (status != EMBAC_OK) {
			return status;
		}
		context->tx_dma_initialized = false;
	}
	return EMBAC_OK;
}

void example_uart_tx_dma_irq(example_uart_dma_t* context) {
	embac_dma_channel_on_irq(&context->tx_dma);
}

void example_uart_rx_dma_irq(example_uart_dma_t* context) {
	embac_dma_channel_on_irq(&context->rx_dma);
}

/* Reads/writes use example_uart_start_read/write(&context->async, ...),
 * exactly as interrupt mode does. UART's IRQ vector must also call
 * example_uart_irq(&context->async), for final TX completion and errors. */
