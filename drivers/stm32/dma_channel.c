#include "internal.h"

static bool instance_valid(embac_dma_channel_instance_t instance) {
	for (unsigned i = 0; i < 16u; ++i)
		if (embac_dmas[i] == instance)
			return instance->regs != NULL;
	return false;
}
bool embac_dma_valid(const embac_dma_channel_t* channel) {
	return channel && channel->_self == channel &&
	       instance_valid(channel->_instance) &&
	       embac_dma_owners[channel->_instance->id] == channel;
}
embac_status_t embac_dma_channel_build(
    const embac_dma_channel_config_t* config, embac_dma_channel_t* channel) {
	if (!config || !channel || (unsigned)config->priority > 3u ||
	    config->interrupt_priority >= 16u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!instance_valid(config->instance))
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t key = embac_lock();
	if (embac_owner_used(channel) || embac_dma_owners[config->instance->id]) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_clock_acquire(embac_active_clocks);
	if (status != EMBAC_OK) {
		embac_unlock(key);
		return status;
	}
	status = embac_irq_acquire(config->instance->irq,
	                            config->interrupt_priority);
	if (status != EMBAC_OK) {
		embac_clock_release(embac_active_clocks);
		embac_unlock(key);
		return status;
	}
	RCC->AHB1ENR |= config->instance->enable_mask | RCC_AHB1ENR_DMAMUX1EN;
	(void)RCC->AHB1ENR;
	config->instance->regs->CCR = 0u;
	config->instance->mux->CCR = 0u;
	embac_clear_flags(&config->instance->controller->IFCR,
	                   &config->instance->controller->ISR,
	                   15u << config->instance->shift);
	*channel = (embac_dma_channel_t){
	    ._self = channel,
	    ._instance = config->instance,
	    ._clocks = embac_active_clocks,
	    ._priority = (uint8_t)config->priority,
	    ._interrupt_priority = config->interrupt_priority};
	embac_dma_owners[config->instance->id] = channel;
	embac_unlock(key);
	return EMBAC_OK;
}
embac_status_t embac_dma_channel_deinit(embac_dma_channel_t* channel) {
	if (!embac_dma_valid(channel))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_lock();
	if (channel->_bound || channel->_active) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	channel->_instance->regs->CCR = 0u;
	channel->_instance->mux->CCR = 0u;
	embac_clear_flags(&channel->_instance->controller->IFCR,
	                   &channel->_instance->controller->ISR,
	                   15u << channel->_instance->shift);
	embac_irq_release(channel->_instance->irq);
	embac_dma_owners[channel->_instance->id] = NULL;
	embac_clock_release(channel->_clocks);
	channel->_self = NULL;
	bool same_controller = false, any = false;
	for (unsigned i = 0; i < 16u; ++i)
		if (embac_dma_owners[i]) {
			any = true;
			if (embac_dmas[i]->controller == channel->_instance->controller)
				same_controller = true;
		}
	if (!same_controller)
		RCC->AHB1ENR &= ~channel->_instance->enable_mask;
	if (!any)
		RCC->AHB1ENR &= ~RCC_AHB1ENR_DMAMUX1EN;
	embac_unlock(key);
	return EMBAC_OK;
}
embac_status_t embac_dma_bind(embac_dma_channel_t* channel, void* owner,
                                uint8_t request) {
	if (!embac_dma_valid(channel))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (channel->_bound || channel->_active)
		return EMBAC_ERROR_RESOURCE_BUSY;
	channel->_bound = owner;
	channel->_instance->mux->CCR = request;
	return EMBAC_OK;
}
void embac_dma_unbind(embac_dma_channel_t* channel, void* owner) {
	if (embac_dma_valid(channel) && channel->_bound == owner &&
	    !channel->_active) {
		channel->_instance->mux->CCR = 0u;
		channel->_bound = NULL;
		channel->_notify = NULL;
		channel->_user = NULL;
	}
}
embac_status_t embac_dma_start(embac_dma_channel_t* channel, bool tx,
                                 volatile uint32_t* peripheral, void* memory,
                                 size_t length,
                                 void (*notify)(void*, embac_status_t),
                                 void* user) {
	if (!embac_dma_valid(channel) || !channel->_bound)
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (channel->_active)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (!length || length > 65535u ||
	    !embac_device_dma_memory(memory, length) || !notify)
		return EMBAC_ERROR_UNSUPPORTED;
	const struct embac_dma_descriptor* instance = channel->_instance;
	instance->regs->CCR = 0u;
	embac_clear_flags(&instance->controller->IFCR, &instance->controller->ISR,
	                   15u << instance->shift);
	instance->regs->CPAR = (uint32_t)(uintptr_t)peripheral;
	instance->regs->CMAR = (uint32_t)(uintptr_t)memory;
	instance->regs->CNDTR = (uint32_t)length;
	channel->_length = length;
	channel->_notify = notify;
	channel->_user = user;
	channel->_active = true;
#ifndef EMBAC_HOST_TEST
	__DMB();
#endif
	instance->regs->CCR = DMA_CCR_MINC | DMA_CCR_TCIE | DMA_CCR_TEIE |
	                      DMA_CCR_EN | (tx ? DMA_CCR_DIR : 0u) |
	                      ((uint32_t)channel->_priority << DMA_CCR_PL_Pos);
	return EMBAC_OK;
}
size_t embac_dma_progress(const embac_dma_channel_t* channel) {
	size_t remaining = channel->_instance->regs->CNDTR;
	return remaining <= channel->_length ? channel->_length - remaining : 0u;
}
embac_status_t embac_dma_stop(embac_dma_channel_t* channel, uint32_t start,
                                uint32_t timeout_ms) {
	if (!embac_dma_valid(channel))
		return EMBAC_ERROR_NOT_INITIALIZED;
	channel->_instance->regs->CCR &= ~DMA_CCR_EN;
	embac_status_t status = embac_wait_bits(
	    &channel->_instance->regs->CCR, DMA_CCR_EN, 0u, start, timeout_ms);
	if (status != EMBAC_OK)
		return status;
	embac_clear_flags(&channel->_instance->controller->IFCR,
	                   &channel->_instance->controller->ISR,
	                   15u << channel->_instance->shift);
	channel->_active = false;
#ifndef EMBAC_HOST_TEST
	__DMB();
#endif
	return EMBAC_OK;
}
void embac_dma_channel_on_irq(embac_dma_channel_t* channel) {
	if (!embac_dma_valid(channel))
		return;
	uint32_t key = embac_lock();
	const struct embac_dma_descriptor* instance = channel->_instance;
	uint32_t flags = (instance->controller->ISR >> instance->shift) & 15u;
	if (!flags) {
		embac_unlock(key);
		return;
	}
	embac_clear_flags(&instance->controller->IFCR, &instance->controller->ISR,
	                   flags << instance->shift);
	if (!channel->_active || !(flags & 10u)) {
		embac_unlock(key);
		return;
	}
	instance->regs->CCR &= ~DMA_CCR_EN;
	if (instance->regs->CCR & DMA_CCR_EN) {
		embac_unlock(key);
		return;
	}
	channel->_active = false;
#ifndef EMBAC_HOST_TEST
	__DMB();
#endif
	void (*notify)(void*, embac_status_t) = channel->_notify;
	void* user = channel->_user;
	embac_unlock(key);
	if (notify)
		notify(user, (flags & 8u) ? EMBAC_ERROR_IO : EMBAC_OK);
}
