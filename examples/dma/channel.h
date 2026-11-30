/* C11 peripheral example; compile against the selected stmini device. */
#ifndef STMINI_EXAMPLE_DMA_CHANNEL_H
#define STMINI_EXAMPLE_DMA_CHANNEL_H

#include <stdint.h>
#include <stmini/hal/dma.h>

stmini_status_t example_dma_channel_open(stmini_dma_channel_instance_t instance,
                                         stmini_dma_priority_t priority,
                                         uint8_t interrupt_priority,
                                         stmini_dma_channel_t* channel);

#endif
