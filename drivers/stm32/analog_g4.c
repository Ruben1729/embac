#include "internal.h"

#if defined(EMBAC_DEVICE_STM32G473CC)
static const void* dac_reservations[2];
static uint16_t dac_borrows[2];
static bool dac_valid(const embac_dac_channel_t* driver) {
	return driver && driver->_self == driver &&
	       (driver->_instance == EMBAC_DAC3_CH1 ||
	        driver->_instance == EMBAC_DAC3_CH2) &&
	       embac_dac_owners[driver->_instance->id] == driver;
}
static embac_status_t settle(uint32_t start, uint32_t timeout_ms) {
	/* A 2-tick interval guarantees >=1 ms even with a 1 ms quantized source,
	 * conservatively exceeding the documented microsecond analog settling. */
	uint32_t phase = embac_time_now_ms();
	while ((uint32_t)(embac_time_now_ms() - phase) < 2u) {
		if (embac_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_poll();
	}
	return EMBAC_OK;
}
static void dac_write(embac_dac_channel_t* driver, uint16_t code) {
	DAC_TypeDef* regs = (DAC_TypeDef*)driver->_instance->base;
	if (driver->_resolution_bits == 8u) {
		if (driver->_instance->channel)
			regs->DHR8R2 = code;
		else
			regs->DHR8R1 = code;
	} else {
		if (driver->_instance->channel)
			regs->DHR12R2 = code;
		else
			regs->DHR12R1 = code;
	}
	regs->SWTRIGR = 1u << driver->_instance->channel;
}
embac_status_t embac_dac_channel_build(
    const embac_dac_channel_config_t* config, embac_dac_channel_t* driver) {
	if (!config || !driver)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (config->instance != EMBAC_DAC3_CH1 &&
	    config->instance != EMBAC_DAC3_CH2)
		return EMBAC_ERROR_UNSUPPORTED;
	if ((config->resolution_bits != 8u && config->resolution_bits != 12u) ||
	    config->output_route != EMBAC_DAC_INTERNAL_ONLY ||
	    config->trigger != EMBAC_DAC_TRIGGER_SOFTWARE)
		return EMBAC_ERROR_UNSUPPORTED;
	if (config->initial_value_raw >= (1u << config->resolution_bits))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status =
	    embac_timeout_valid(config->initialization_timeout_ms);
	if (status != EMBAC_OK)
		return status;
	unsigned id = config->instance->id, shift = config->instance->channel * 16u;
	uint32_t key = embac_lock();
	if (embac_owner_used(driver) || embac_dac_owners[id] ||
	    dac_reservations[id]) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	status = embac_clock_acquire(embac_active_clocks);
	if (status != EMBAC_OK) {
		embac_unlock(key);
		return status;
	}
	dac_reservations[id] = driver;
	RCC->AHB2ENR |= RCC_AHB2ENR_DAC3EN;
	(void)RCC->AHB2ENR;
	DAC_TypeDef* regs = (DAC_TypeDef*)config->instance->base;
	regs->CR &= ~(0xffffu << shift);
	regs->MCR = (regs->MCR & ~(7u << shift)) |
	            (3u << shift); /* Normal, internal, unbuffered. */
	regs->CR |= (DAC_CR_TEN1 | DAC_CR_EN1) << shift;
	embac_unlock(key);
	uint32_t start = embac_time_now_ms();
	status = embac_wait_bits(&regs->SR, DAC_SR_DAC1RDY << shift,
	                          DAC_SR_DAC1RDY << shift, start,
	                          config->initialization_timeout_ms);
	if (status == EMBAC_OK) {
		embac_dac_channel_t temporary = {
		    ._instance = config->instance,
		    ._resolution_bits = config->resolution_bits};
		dac_write(&temporary, config->initial_value_raw);
		status = settle(start, config->initialization_timeout_ms);
	}
	key = embac_lock();
	dac_reservations[id] = NULL;
	if (status != EMBAC_OK) {
		regs->CR &= ~(0xffffu << shift);
		embac_clock_release(embac_active_clocks);
		embac_unlock(key);
		return status;
	}
	*driver = (embac_dac_channel_t){
	    ._self = driver,
	    ._instance = config->instance,
	    ._clocks = embac_active_clocks,
	    ._resolution_bits = config->resolution_bits};
	embac_dac_owners[id] = driver;
	embac_unlock(key);
	return EMBAC_OK;
}
embac_status_t embac_dac_channel_write_raw(embac_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms) {
	if (!dac_valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (code >= (1u << driver->_resolution_bits))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	uint32_t start = embac_time_now_ms(),
	         shift = driver->_instance->channel * 16u;
	DAC_TypeDef* regs = (DAC_TypeDef*)driver->_instance->base;
	status = embac_wait_bits(&regs->SR, DAC_SR_DAC1RDY << shift,
	                          DAC_SR_DAC1RDY << shift, start, timeout_ms);
	if (status != EMBAC_OK)
		return status;
	dac_write(driver, code);
	return settle(start, timeout_ms);
}
embac_status_t embac_dac_channel_deinit(embac_dac_channel_t* driver) {
	if (!dac_valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_lock();
	if (dac_borrows[driver->_instance->id]) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	DAC_TypeDef* regs = (DAC_TypeDef*)driver->_instance->base;
	regs->CR &= ~(0xffffu << (16u * driver->_instance->channel));
	embac_dac_owners[driver->_instance->id] = NULL;
	embac_clock_release(driver->_clocks);
	driver->_self = NULL;
	if (!embac_dac_owners[0] && !embac_dac_owners[1] &&
	    !dac_reservations[0] && !dac_reservations[1])
		RCC->AHB2ENR &= ~RCC_AHB2ENR_DAC3EN;
	embac_unlock(key);
	return EMBAC_OK;
}
static bool comp_valid(const embac_comparator_t* driver) {
	return driver && driver->_self == driver &&
	       (driver->_instance == EMBAC_COMP1 ||
	        driver->_instance == EMBAC_COMP2) &&
	       embac_comp_owners[driver->_instance->id] == driver;
}
embac_status_t embac_comparator_build(
    const embac_comparator_config_t* config, embac_comparator_t* driver) {
	if (!config || !driver || (unsigned)config->hysteresis > 7u ||
	    (unsigned)config->output_polarity > 1u ||
	    config->positive_pin == config->output_pin)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (config->instance != EMBAC_COMP1 && config->instance != EMBAC_COMP2)
		return EMBAC_ERROR_UNSUPPORTED;
	if (!dac_valid(config->negative_dac) ||
	    config->negative_dac->_instance->id != config->instance->dac_channel)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	const embac_route_t* positive = embac_find_route(
	    config->instance->routes, config->instance->route_count,
	    config->positive_pin, ROUTE_POSITIVE);
	const embac_route_t* output = embac_find_route(
	    config->instance->routes, config->instance->route_count,
	    config->output_pin, ROUTE_OUTPUT);
	if (!positive || !output)
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t key = embac_lock();
	if (embac_owner_used(driver) || embac_comp_owners[config->instance->id]) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_clock_acquire(embac_active_clocks);
	if (status != EMBAC_OK) {
		embac_unlock(key);
		return status;
	}
	status = embac_pin_claim(config->positive_pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_clock;
	status = embac_pin_claim(config->output_pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_input;
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
	(void)RCC->APB2ENR;
	COMP_TypeDef* regs = (COMP_TypeDef*)config->instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		status = EMBAC_ERROR_RESOURCE_BUSY;
		goto fail_output;
	}
	embac_pin_mode(config->positive_pin, 3u, false, EMBAC_GPIO_PULL_NONE,
	                EMBAC_GPIO_SPEED_LOW, 0u);
	regs->CSR = COMP_CSR_INMSEL_2 |
	            ((uint32_t)positive->selector << COMP_CSR_INPSEL_Pos) |
	            ((uint32_t)config->hysteresis << COMP_CSR_HYST_Pos) |
	            (config->output_polarity == EMBAC_COMPARATOR_INVERTED
	                 ? COMP_CSR_POLARITY
	                 : 0u) |
	            COMP_CSR_EN;
	/* Publish ownership/dependency before the short settling wait. */
	*driver = (embac_comparator_t){._self = driver,
	                                ._instance = config->instance,
	                                ._clocks = embac_active_clocks,
	                                ._reference = config->negative_dac,
	                                ._positive_pin = config->positive_pin,
	                                ._output_pin = config->output_pin};
	++dac_borrows[config->negative_dac->_instance->id];
	embac_comp_owners[config->instance->id] = driver;
	embac_unlock(key);
	(void)settle(embac_time_now_ms(), 100u);
	key = embac_lock();
	embac_pin_mode(config->output_pin, 2u, false, EMBAC_GPIO_PULL_NONE,
	                EMBAC_GPIO_SPEED_LOW, output->af);
	embac_unlock(key);
	return EMBAC_OK;
fail_output:
	embac_pin_release(config->output_pin, driver);
fail_input:
	embac_pin_release(config->positive_pin, driver);
fail_clock:
	embac_clock_release(embac_active_clocks);
	embac_unlock(key);
	return status;
}
embac_status_t embac_comparator_deinit(embac_comparator_t* driver) {
	if (!comp_valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_lock();
	COMP_TypeDef* regs = (COMP_TypeDef*)driver->_instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	regs->CSR &= ~COMP_CSR_EN;
	--dac_borrows[driver->_reference->_instance->id];
	embac_pin_release(driver->_positive_pin, driver);
	embac_pin_release(driver->_output_pin, driver);
	embac_comp_owners[driver->_instance->id] = NULL;
	embac_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_unlock(key);
	return EMBAC_OK;
}
embac_status_t embac_comparator_read(const embac_comparator_t* driver,
                                       embac_comparator_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!comp_valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = (((COMP_TypeDef*)driver->_instance->base)->CSR & COMP_CSR_VALUE)
	             ? EMBAC_COMPARATOR_HIGH
	             : EMBAC_COMPARATOR_LOW;
	return EMBAC_OK;
}
embac_status_t embac_comparator_set_options(
    embac_comparator_t* driver, embac_comparator_hysteresis_t hysteresis,
    embac_comparator_polarity_t polarity) {
	if ((unsigned)hysteresis > 7u || (unsigned)polarity > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!comp_valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_lock();
	COMP_TypeDef* regs = (COMP_TypeDef*)driver->_instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	regs->CSR = (regs->CSR & ~(COMP_CSR_HYST | COMP_CSR_POLARITY)) |
	            ((uint32_t)hysteresis << COMP_CSR_HYST_Pos) |
	            (polarity == EMBAC_COMPARATOR_INVERTED ? COMP_CSR_POLARITY
	                                                    : 0u);
	embac_unlock(key);
	return EMBAC_OK;
}
#else
embac_status_t embac_dac_channel_build(
    const embac_dac_channel_config_t* config, embac_dac_channel_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_dac_channel_deinit(embac_dac_channel_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_dac_channel_write_raw(embac_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms) {
	(void)driver;
	(void)code;
	(void)timeout_ms;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_build(
    const embac_comparator_config_t* config, embac_comparator_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_deinit(embac_comparator_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_read(const embac_comparator_t* driver,
                                       embac_comparator_level_t* level) {
	(void)driver;
	(void)level;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_set_options(
    embac_comparator_t* driver, embac_comparator_hysteresis_t hysteresis,
    embac_comparator_polarity_t polarity) {
	(void)driver;
	(void)hysteresis;
	(void)polarity;
	return EMBAC_ERROR_UNSUPPORTED;
}
#endif
