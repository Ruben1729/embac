/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_DMA_H
#define EMBAC_HAL_DMA_H

#include "clocks.h"
typedef enum {
	EMBAC_DMA_PRIORITY_LOW,
	EMBAC_DMA_PRIORITY_MEDIUM,
	EMBAC_DMA_PRIORITY_HIGH,
	EMBAC_DMA_PRIORITY_VERY_HIGH
} embac_dma_priority_t;
typedef struct {
	embac_dma_channel_instance_t instance;
	embac_dma_priority_t priority;
	uint8_t interrupt_priority;
} embac_dma_channel_config_t;
typedef struct embac_dma_channel {
	const void* _self;
	embac_dma_channel_instance_t _instance;
	const embac_clocks_t* _clocks;
	void* _bound;
	void (*_notify)(void* user, embac_status_t status);
	void* _user;
	size_t _length;
	uint8_t _priority, _interrupt_priority;
	bool _active;
} embac_dma_channel_t;
static inline embac_dma_channel_config_t embac_dma_channel_config(
    embac_dma_channel_instance_t instance) {
	return (embac_dma_channel_config_t){.instance = instance,
	                                     .priority = EMBAC_DMA_PRIORITY_LOW,
	                                     .interrupt_priority = 4u};
}
static inline void embac_dma_channel_with_priority(
    embac_dma_channel_config_t* config, embac_dma_priority_t value) {
	if (config != NULL)
		config->priority = value;
}
static inline void embac_dma_channel_with_interrupt_priority(
    embac_dma_channel_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}

embac_status_t embac_dma_channel_build(
    const embac_dma_channel_config_t* config, embac_dma_channel_t* channel);
embac_status_t embac_dma_channel_deinit(embac_dma_channel_t* channel);
void embac_dma_channel_on_irq(embac_dma_channel_t* channel);

#endif
