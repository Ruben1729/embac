/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_DMA_H
#define STMINI_HAL_DMA_H

#include "clocks.h"
typedef enum {
	STMINI_DMA_PRIORITY_LOW,
	STMINI_DMA_PRIORITY_MEDIUM,
	STMINI_DMA_PRIORITY_HIGH,
	STMINI_DMA_PRIORITY_VERY_HIGH
} stmini_dma_priority_t;
typedef struct {
	stmini_dma_channel_instance_t instance;
	stmini_dma_priority_t priority;
	uint8_t interrupt_priority;
} stmini_dma_channel_config_t;
typedef struct stmini_dma_channel {
	const void* _self;
	stmini_dma_channel_instance_t _instance;
	const stmini_clocks_t* _clocks;
	void* _bound;
	void (*_notify)(void* user, stmini_status_t status);
	void* _user;
	size_t _length;
	uint8_t _priority, _interrupt_priority;
	bool _active;
} stmini_dma_channel_t;
static inline stmini_dma_channel_config_t stmini_dma_channel_config(
    stmini_dma_channel_instance_t instance) {
	return (stmini_dma_channel_config_t){.instance = instance,
	                                     .priority = STMINI_DMA_PRIORITY_LOW,
	                                     .interrupt_priority = 8u};
}
static inline void stmini_dma_channel_with_priority(
    stmini_dma_channel_config_t* config, stmini_dma_priority_t value) {
	if (config != NULL)
		config->priority = value;
}
static inline void stmini_dma_channel_with_interrupt_priority(
    stmini_dma_channel_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}

stmini_status_t stmini_dma_channel_build(
    const stmini_dma_channel_config_t* config, stmini_dma_channel_t* channel);
stmini_status_t stmini_dma_channel_deinit(stmini_dma_channel_t* channel);
void stmini_dma_channel_on_irq(stmini_dma_channel_t* channel);

#endif
