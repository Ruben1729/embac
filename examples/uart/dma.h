/* C11 peripheral example; compile against the selected embac device. */
#ifndef EMBAC_EXAMPLE_UART_DMA_H
#define EMBAC_EXAMPLE_UART_DMA_H

#include "../dma/channel.h"
#include "common.h"

/* Zero-initialize before first open. All members stay at stable addresses. */
typedef struct {
	example_uart_async_t async;
	embac_dma_channel_t tx_dma;
	embac_dma_channel_t rx_dma;
	bool tx_dma_initialized;
	bool rx_dma_initialized;
} example_uart_dma_t;

embac_status_t example_uart_dma_open(example_uart_dma_t* context,
                                      const example_uart_settings_t* settings,
                                      embac_dma_channel_instance_t tx_instance,
                                      embac_dma_channel_instance_t rx_instance,
                                      embac_dma_priority_t dma_priority,
                                      uint8_t dma_interrupt_priority);

embac_status_t example_uart_dma_close(example_uart_dma_t* context,
                                       uint32_t abort_timeout_ms);

void example_uart_tx_dma_irq(example_uart_dma_t* context);
void example_uart_rx_dma_irq(example_uart_dma_t* context);

#endif
