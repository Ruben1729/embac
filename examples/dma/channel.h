/* C11 peripheral example; compile against the selected embac device. */
#ifndef EMBAC_EXAMPLE_DMA_CHANNEL_H
#define EMBAC_EXAMPLE_DMA_CHANNEL_H

#include <stdint.h>
#include <embac/hal/dma.h>

embac_status_t example_dma_channel_open(embac_dma_channel_instance_t instance,
                                         embac_dma_priority_t priority,
                                         uint8_t interrupt_priority,
                                         embac_dma_channel_t* channel);

#endif
