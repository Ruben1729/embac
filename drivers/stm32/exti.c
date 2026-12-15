#include "internal.h"
static bool valid(const embac_exti_input_t* driver) {
	return driver && driver->_self == driver &&
	       embac_pin_owned(driver->_pin, driver) &&
	       embac_exti_owners[EMBAC_PIN_INDEX(driver->_pin)] == driver;
}
embac_status_t embac_exti_input_build(
    const embac_exti_input_config_t* config, embac_exti_input_t* driver) {
	if (!config || !driver || !embac_device_pin_available(config->pin) ||
	    (unsigned)config->pull > 2u || (unsigned)config->edge < 1u ||
	    (unsigned)config->edge > 3u || config->interrupt_priority >= 16u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	unsigned line = EMBAC_PIN_INDEX(config->pin);
	uint32_t bit = 1u << line, key = embac_lock();
	if (embac_owner_used(driver) || embac_exti_owners[line]) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_clock_acquire(embac_active_clocks);
	if (status != EMBAC_OK) {
		embac_unlock(key);
		return status;
	}
	status = embac_pin_claim(config->pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_clock;
	status = embac_irq_acquire(embac_exti_irq(line),
	                            config->interrupt_priority);
	if (status != EMBAC_OK)
		goto fail_pin;
#if defined(EMBAC_DEVICE_STM32G473CC)
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
	(void)RCC->APB2ENR;
#endif
	EXTI->IMR1 &= ~bit;
	unsigned shift = (line & 3u) * 4u;
	SYSCFG->EXTICR[line >> 2u] = (SYSCFG->EXTICR[line >> 2u] &
	                              ~(15u << shift)) |
	                             ((uint32_t)EMBAC_PIN_PORT(config->pin) << shift);
	EXTI->RTSR1 = (EXTI->RTSR1 & ~bit) |
	              ((config->edge & EMBAC_EXTI_RISING_EDGE) ? bit : 0u);
	EXTI->FTSR1 = (EXTI->FTSR1 & ~bit) |
	              ((config->edge & EMBAC_EXTI_FALLING_EDGE) ? bit : 0u);
	embac_clear_flags(&EXTI->PR1, &EXTI->PR1, bit);
	embac_pin_mode(config->pin, 0u, false, config->pull, EMBAC_GPIO_SPEED_LOW,
	                0u);
	*driver = (embac_exti_input_t){._self = driver,
	                                ._clocks = embac_active_clocks,
	                                ._pin = config->pin,
	                                ._edge = (uint8_t)config->edge};
	embac_exti_owners[line] = driver;
	EXTI->IMR1 |= bit;
	embac_unlock(key);
	return EMBAC_OK;
fail_pin:
	embac_pin_release(config->pin, driver);
fail_clock:
	embac_clock_release(embac_active_clocks);
	embac_unlock(key);
	return status;
}
embac_status_t embac_exti_input_read(const embac_exti_input_t* driver,
                                       embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}
embac_status_t embac_exti_input_wait_for_level(embac_exti_input_t* driver,
                                                 embac_gpio_level_t level,
                                                 uint32_t timeout_ms) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if ((unsigned)level > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	if (!((level == EMBAC_GPIO_HIGH ? EMBAC_EXTI_RISING_EDGE
	                                 : EMBAC_EXTI_FALLING_EDGE) &
	      driver->_edge))
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t start = embac_time_now_ms();
	/* The subscription remains armed. Repeated level checks close any gap
	 * between observing a level and servicing its pending edge. */
	for (;;) {
		if (embac_pin_read(driver->_pin) == (level == EMBAC_GPIO_HIGH))
			return EMBAC_OK;
		if (embac_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_poll();
	}
}
void embac_exti_on_irq(void) {
	uint32_t key = embac_lock(), pending = EXTI->PR1 & EXTI->IMR1 & 0xffffu;
	for (unsigned line = 0; line < 16u; ++line)
		if ((pending & (1u << line)) && embac_exti_owners[line]) {
			embac_clear_flags(&EXTI->PR1, &EXTI->PR1, 1u << line);
			++embac_exti_owners[line]->_events;
		}
	embac_unlock(key);
}
embac_status_t embac_exti_input_deinit(embac_exti_input_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	unsigned line = EMBAC_PIN_INDEX(driver->_pin);
	uint32_t key = embac_lock(), bit = 1u << line;
	EXTI->IMR1 &= ~bit;
	EXTI->RTSR1 &= ~bit;
	EXTI->FTSR1 &= ~bit;
	embac_clear_flags(&EXTI->PR1, &EXTI->PR1, bit);
	embac_exti_owners[line] = NULL;
	embac_irq_release(embac_exti_irq(line));
	embac_pin_release(driver->_pin, driver);
	embac_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_unlock(key);
	return EMBAC_OK;
}
