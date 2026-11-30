/* C11 peripheral example; compile against the selected stmini device. */
#ifndef STMINI_EXAMPLE_UART_DMA_H
#define STMINI_EXAMPLE_UART_DMA_H

#include "../dma/channel.h"
#include "common.h"

/* Zero-initialize before first open. All members stay at stable addresses. */
typedef struct {
	example_uart_async_t async;
	stmini_dma_channel_t tx_dma;
	stmini_dma_channel_t rx_dma;
	bool tx_dma_initialized;
	bool rx_dma_initialized;
} example_uart_dma_t;

stmini_status_t example_uart_dma_open(example_uart_dma_t* context,
                                      const example_uart_settings_t* settings,
                                      stmini_dma_channel_instance_t tx_instance,
                                      stmini_dma_channel_instance_t rx_instance,
                                      stmini_dma_priority_t dma_priority,
                                      uint8_t dma_interrupt_priority);

stmini_status_t example_uart_dma_close(example_uart_dma_t* context,
                                       uint32_t abort_timeout_ms);

void example_uart_tx_dma_irq(example_uart_dma_t* context);
void example_uart_rx_dma_irq(example_uart_dma_t* context);

#endif
