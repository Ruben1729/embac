#include "internal.h"

static bool instance_valid(stmini_dma_channel_instance_t instance) {
	for (unsigned i = 0; i < 16u; ++i)
		if (stmini_dmas[i] == instance)
			return instance->regs != NULL;
	return false;
}
bool stmini_dma_valid(const stmini_dma_channel_t* channel) {
	return channel && channel->_self == channel &&
	       instance_valid(channel->_instance) &&
	       stmini_dma_owners[channel->_instance->id] == channel;
}
stmini_status_t stmini_dma_channel_build(
    const stmini_dma_channel_config_t* config, stmini_dma_channel_t* channel) {
	if (!config || !channel || (unsigned)config->priority > 3u ||
	    config->interrupt_priority >= 16u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!instance_valid(config->instance))
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (stmini_owner_used(channel) || stmini_dma_owners[config->instance->id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = stmini_clock_acquire(stmini_active_clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_irq_acquire(config->instance->irq,
	                            config->interrupt_priority);
	if (status != STMINI_OK) {
		stmini_clock_release(stmini_active_clocks);
		stmini_unlock(key);
		return status;
	}
	RCC->AHB1ENR |= config->instance->enable_mask | RCC_AHB1ENR_DMAMUX1EN;
	(void)RCC->AHB1ENR;
	config->instance->regs->CCR = 0u;
	config->instance->mux->CCR = 0u;
	stmini_clear_flags(&config->instance->controller->IFCR,
	                   &config->instance->controller->ISR,
	                   15u << config->instance->shift);
	*channel = (stmini_dma_channel_t){
	    ._self = channel,
	    ._instance = config->instance,
	    ._clocks = stmini_active_clocks,
	    ._priority = (uint8_t)config->priority,
	    ._interrupt_priority = config->interrupt_priority};
	stmini_dma_owners[config->instance->id] = channel;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_dma_channel_deinit(stmini_dma_channel_t* channel) {
	if (!stmini_dma_valid(channel))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (channel->_bound || channel->_active) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	channel->_instance->regs->CCR = 0u;
	channel->_instance->mux->CCR = 0u;
	stmini_clear_flags(&channel->_instance->controller->IFCR,
	                   &channel->_instance->controller->ISR,
	                   15u << channel->_instance->shift);
	stmini_irq_release(channel->_instance->irq);
	stmini_dma_owners[channel->_instance->id] = NULL;
	stmini_clock_release(channel->_clocks);
	channel->_self = NULL;
	bool same_controller = false, any = false;
	for (unsigned i = 0; i < 16u; ++i)
		if (stmini_dma_owners[i]) {
			any = true;
			if (stmini_dmas[i]->controller == channel->_instance->controller)
				same_controller = true;
		}
	if (!same_controller)
		RCC->AHB1ENR &= ~channel->_instance->enable_mask;
	if (!any)
		RCC->AHB1ENR &= ~RCC_AHB1ENR_DMAMUX1EN;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_dma_bind(stmini_dma_channel_t* channel, void* owner,
                                uint8_t request) {
	if (!stmini_dma_valid(channel))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (channel->_bound || channel->_active)
		return STMINI_ERROR_RESOURCE_BUSY;
	channel->_bound = owner;
	channel->_instance->mux->CCR = request;
	return STMINI_OK;
}
void stmini_dma_unbind(stmini_dma_channel_t* channel, void* owner) {
	if (stmini_dma_valid(channel) && channel->_bound == owner &&
	    !channel->_active) {
		channel->_instance->mux->CCR = 0u;
		channel->_bound = NULL;
		channel->_notify = NULL;
		channel->_user = NULL;
	}
}
stmini_status_t stmini_dma_start(stmini_dma_channel_t* channel, bool tx,
                                 volatile uint32_t* peripheral, void* memory,
                                 size_t length,
                                 void (*notify)(void*, stmini_status_t),
                                 void* user) {
	if (!stmini_dma_valid(channel) || !channel->_bound)
		return STMINI_ERROR_NOT_INITIALIZED;
	if (channel->_active)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (!length || length > 65535u ||
	    !stmini_device_dma_memory(memory, length) || !notify)
		return STMINI_ERROR_UNSUPPORTED;
	const struct stmini_dma_descriptor* instance = channel->_instance;
	instance->regs->CCR = 0u;
	stmini_clear_flags(&instance->controller->IFCR, &instance->controller->ISR,
	                   15u << instance->shift);
	instance->regs->CPAR = (uint32_t)(uintptr_t)peripheral;
	instance->regs->CMAR = (uint32_t)(uintptr_t)memory;
	instance->regs->CNDTR = (uint32_t)length;
	channel->_length = length;
	channel->_notify = notify;
	channel->_user = user;
	channel->_active = true;
#ifndef STMINI_HOST_TEST
	__DMB();
#endif
	instance->regs->CCR = DMA_CCR_MINC | DMA_CCR_TCIE | DMA_CCR_TEIE |
	                      DMA_CCR_EN | (tx ? DMA_CCR_DIR : 0u) |
	                      ((uint32_t)channel->_priority << DMA_CCR_PL_Pos);
	return STMINI_OK;
}
size_t stmini_dma_progress(const stmini_dma_channel_t* channel) {
	size_t remaining = channel->_instance->regs->CNDTR;
	return remaining <= channel->_length ? channel->_length - remaining : 0u;
}
stmini_status_t stmini_dma_stop(stmini_dma_channel_t* channel, uint32_t start,
                                uint32_t timeout_ms) {
	if (!stmini_dma_valid(channel))
		return STMINI_ERROR_NOT_INITIALIZED;
	channel->_instance->regs->CCR &= ~DMA_CCR_EN;
	stmini_status_t status = stmini_wait_bits(
	    &channel->_instance->regs->CCR, DMA_CCR_EN, 0u, start, timeout_ms);
	if (status != STMINI_OK)
		return status;
	stmini_clear_flags(&channel->_instance->controller->IFCR,
	                   &channel->_instance->controller->ISR,
	                   15u << channel->_instance->shift);
	channel->_active = false;
#ifndef STMINI_HOST_TEST
	__DMB();
#endif
	return STMINI_OK;
}
void stmini_dma_channel_on_irq(stmini_dma_channel_t* channel) {
	if (!stmini_dma_valid(channel))
		return;
	uint32_t key = stmini_lock();
	const struct stmini_dma_descriptor* instance = channel->_instance;
	uint32_t flags = (instance->controller->ISR >> instance->shift) & 15u;
	if (!flags) {
		stmini_unlock(key);
		return;
	}
	stmini_clear_flags(&instance->controller->IFCR, &instance->controller->ISR,
	                   flags << instance->shift);
	if (!channel->_active || !(flags & 10u)) {
		stmini_unlock(key);
		return;
	}
	instance->regs->CCR &= ~DMA_CCR_EN;
	if (instance->regs->CCR & DMA_CCR_EN) {
		stmini_unlock(key);
		return;
	}
	channel->_active = false;
#ifndef STMINI_HOST_TEST
	__DMB();
#endif
	void (*notify)(void*, stmini_status_t) = channel->_notify;
	void* user = channel->_user;
	stmini_unlock(key);
	if (notify)
		notify(user, (flags & 8u) ? STMINI_ERROR_IO : STMINI_OK);
}
