#include "internal.h"

#if defined(STMINI_DEVICE_STM32G473CC)
static const void* dac_reservations[2];
static uint16_t dac_borrows[2];
static bool dac_valid(const stmini_dac_channel_t* driver) {
	return driver && driver->_self == driver &&
	       (driver->_instance == STMINI_DAC3_CH1 ||
	        driver->_instance == STMINI_DAC3_CH2) &&
	       stmini_dac_owners[driver->_instance->id] == driver;
}
static stmini_status_t settle(uint32_t start, uint32_t timeout_ms) {
	/* A 2-tick interval guarantees >=1 ms even with a 1 ms quantized source,
	 * conservatively exceeding the documented microsecond analog settling. */
	uint32_t phase = stmini_time_now_ms();
	while ((uint32_t)(stmini_time_now_ms() - phase) < 2u) {
		if (stmini_expired(start, timeout_ms))
			return STMINI_ERROR_TIMEOUT;
		stmini_poll();
	}
	return STMINI_OK;
}
static void dac_write(stmini_dac_channel_t* driver, uint16_t code) {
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
stmini_status_t stmini_dac_channel_build(
    const stmini_dac_channel_config_t* config, stmini_dac_channel_t* driver) {
	if (!config || !driver)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (config->instance != STMINI_DAC3_CH1 &&
	    config->instance != STMINI_DAC3_CH2)
		return STMINI_ERROR_UNSUPPORTED;
	if ((config->resolution_bits != 8u && config->resolution_bits != 12u) ||
	    config->output_route != STMINI_DAC_INTERNAL_ONLY ||
	    config->trigger != STMINI_DAC_TRIGGER_SOFTWARE)
		return STMINI_ERROR_UNSUPPORTED;
	if (config->initial_value_raw >= (1u << config->resolution_bits))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status =
	    stmini_timeout_valid(config->initialization_timeout_ms);
	if (status != STMINI_OK)
		return status;
	unsigned id = config->instance->id, shift = config->instance->channel * 16u;
	uint32_t key = stmini_lock();
	if (stmini_owner_used(driver) || stmini_dac_owners[id] ||
	    dac_reservations[id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	status = stmini_clock_acquire(stmini_active_clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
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
	stmini_unlock(key);
	uint32_t start = stmini_time_now_ms();
	status = stmini_wait_bits(&regs->SR, DAC_SR_DAC1RDY << shift,
	                          DAC_SR_DAC1RDY << shift, start,
	                          config->initialization_timeout_ms);
	if (status == STMINI_OK) {
		stmini_dac_channel_t temporary = {
		    ._instance = config->instance,
		    ._resolution_bits = config->resolution_bits};
		dac_write(&temporary, config->initial_value_raw);
		status = settle(start, config->initialization_timeout_ms);
	}
	key = stmini_lock();
	dac_reservations[id] = NULL;
	if (status != STMINI_OK) {
		regs->CR &= ~(0xffffu << shift);
		stmini_clock_release(stmini_active_clocks);
		stmini_unlock(key);
		return status;
	}
	*driver = (stmini_dac_channel_t){
	    ._self = driver,
	    ._instance = config->instance,
	    ._clocks = stmini_active_clocks,
	    ._resolution_bits = config->resolution_bits};
	stmini_dac_owners[id] = driver;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_dac_channel_write_raw(stmini_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms) {
	if (!dac_valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (code >= (1u << driver->_resolution_bits))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t start = stmini_time_now_ms(),
	         shift = driver->_instance->channel * 16u;
	DAC_TypeDef* regs = (DAC_TypeDef*)driver->_instance->base;
	status = stmini_wait_bits(&regs->SR, DAC_SR_DAC1RDY << shift,
	                          DAC_SR_DAC1RDY << shift, start, timeout_ms);
	if (status != STMINI_OK)
		return status;
	dac_write(driver, code);
	return settle(start, timeout_ms);
}
stmini_status_t stmini_dac_channel_deinit(stmini_dac_channel_t* driver) {
	if (!dac_valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (dac_borrows[driver->_instance->id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	DAC_TypeDef* regs = (DAC_TypeDef*)driver->_instance->base;
	regs->CR &= ~(0xffffu << (16u * driver->_instance->channel));
	stmini_dac_owners[driver->_instance->id] = NULL;
	stmini_clock_release(driver->_clocks);
	driver->_self = NULL;
	if (!stmini_dac_owners[0] && !stmini_dac_owners[1] &&
	    !dac_reservations[0] && !dac_reservations[1])
		RCC->AHB2ENR &= ~RCC_AHB2ENR_DAC3EN;
	stmini_unlock(key);
	return STMINI_OK;
}
static bool comp_valid(const stmini_comparator_t* driver) {
	return driver && driver->_self == driver &&
	       (driver->_instance == STMINI_COMP1 ||
	        driver->_instance == STMINI_COMP2) &&
	       stmini_comp_owners[driver->_instance->id] == driver;
}
stmini_status_t stmini_comparator_build(
    const stmini_comparator_config_t* config, stmini_comparator_t* driver) {
	if (!config || !driver || (unsigned)config->hysteresis > 7u ||
	    (unsigned)config->output_polarity > 1u ||
	    config->positive_pin == config->output_pin)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (config->instance != STMINI_COMP1 && config->instance != STMINI_COMP2)
		return STMINI_ERROR_UNSUPPORTED;
	if (!dac_valid(config->negative_dac) ||
	    config->negative_dac->_instance->id != config->instance->dac_channel)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	const stmini_route_t* positive = stmini_find_route(
	    config->instance->routes, config->instance->route_count,
	    config->positive_pin, ROUTE_POSITIVE);
	const stmini_route_t* output = stmini_find_route(
	    config->instance->routes, config->instance->route_count,
	    config->output_pin, ROUTE_OUTPUT);
	if (!positive || !output)
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (stmini_owner_used(driver) || stmini_comp_owners[config->instance->id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = stmini_clock_acquire(stmini_active_clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_pin_claim(config->positive_pin, driver, false);
	if (status != STMINI_OK)
		goto fail_clock;
	status = stmini_pin_claim(config->output_pin, driver, false);
	if (status != STMINI_OK)
		goto fail_input;
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
	(void)RCC->APB2ENR;
	COMP_TypeDef* regs = (COMP_TypeDef*)config->instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		status = STMINI_ERROR_RESOURCE_BUSY;
		goto fail_output;
	}
	stmini_pin_mode(config->positive_pin, 3u, false, STMINI_GPIO_PULL_NONE,
	                STMINI_GPIO_SPEED_LOW, 0u);
	regs->CSR = COMP_CSR_INMSEL_2 |
	            ((uint32_t)positive->selector << COMP_CSR_INPSEL_Pos) |
	            ((uint32_t)config->hysteresis << COMP_CSR_HYST_Pos) |
	            (config->output_polarity == STMINI_COMPARATOR_INVERTED
	                 ? COMP_CSR_POLARITY
	                 : 0u) |
	            COMP_CSR_EN;
	/* Publish ownership/dependency before the short settling wait. */
	*driver = (stmini_comparator_t){._self = driver,
	                                ._instance = config->instance,
	                                ._clocks = stmini_active_clocks,
	                                ._reference = config->negative_dac,
	                                ._positive_pin = config->positive_pin,
	                                ._output_pin = config->output_pin};
	++dac_borrows[config->negative_dac->_instance->id];
	stmini_comp_owners[config->instance->id] = driver;
	stmini_unlock(key);
	(void)settle(stmini_time_now_ms(), 100u);
	key = stmini_lock();
	stmini_pin_mode(config->output_pin, 2u, false, STMINI_GPIO_PULL_NONE,
	                STMINI_GPIO_SPEED_LOW, output->af);
	stmini_unlock(key);
	return STMINI_OK;
fail_output:
	stmini_pin_release(config->output_pin, driver);
fail_input:
	stmini_pin_release(config->positive_pin, driver);
fail_clock:
	stmini_clock_release(stmini_active_clocks);
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_comparator_deinit(stmini_comparator_t* driver) {
	if (!comp_valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	COMP_TypeDef* regs = (COMP_TypeDef*)driver->_instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	regs->CSR &= ~COMP_CSR_EN;
	--dac_borrows[driver->_reference->_instance->id];
	stmini_pin_release(driver->_positive_pin, driver);
	stmini_pin_release(driver->_output_pin, driver);
	stmini_comp_owners[driver->_instance->id] = NULL;
	stmini_clock_release(driver->_clocks);
	driver->_self = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_comparator_read(const stmini_comparator_t* driver,
                                       stmini_comparator_level_t* level) {
	if (!level)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!comp_valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	*level = (((COMP_TypeDef*)driver->_instance->base)->CSR & COMP_CSR_VALUE)
	             ? STMINI_COMPARATOR_HIGH
	             : STMINI_COMPARATOR_LOW;
	return STMINI_OK;
}
stmini_status_t stmini_comparator_set_options(
    stmini_comparator_t* driver, stmini_comparator_hysteresis_t hysteresis,
    stmini_comparator_polarity_t polarity) {
	if ((unsigned)hysteresis > 7u || (unsigned)polarity > 1u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!comp_valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	COMP_TypeDef* regs = (COMP_TypeDef*)driver->_instance->base;
	if (regs->CSR & COMP_CSR_LOCK) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	regs->CSR = (regs->CSR & ~(COMP_CSR_HYST | COMP_CSR_POLARITY)) |
	            ((uint32_t)hysteresis << COMP_CSR_HYST_Pos) |
	            (polarity == STMINI_COMPARATOR_INVERTED ? COMP_CSR_POLARITY
	                                                    : 0u);
	stmini_unlock(key);
	return STMINI_OK;
}
#else
stmini_status_t stmini_dac_channel_build(
    const stmini_dac_channel_config_t* config, stmini_dac_channel_t* driver) {
	(void)config;
	(void)driver;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_dac_channel_deinit(stmini_dac_channel_t* driver) {
	(void)driver;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_dac_channel_write_raw(stmini_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms) {
	(void)driver;
	(void)code;
	(void)timeout_ms;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_comparator_build(
    const stmini_comparator_config_t* config, stmini_comparator_t* driver) {
	(void)config;
	(void)driver;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_comparator_deinit(stmini_comparator_t* driver) {
	(void)driver;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_comparator_read(const stmini_comparator_t* driver,
                                       stmini_comparator_level_t* level) {
	(void)driver;
	(void)level;
	return STMINI_ERROR_UNSUPPORTED;
}
stmini_status_t stmini_comparator_set_options(
    stmini_comparator_t* driver, stmini_comparator_hysteresis_t hysteresis,
    stmini_comparator_polarity_t polarity) {
	(void)driver;
	(void)hysteresis;
	(void)polarity;
	return STMINI_ERROR_UNSUPPORTED;
}
#endif
