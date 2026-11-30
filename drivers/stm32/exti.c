#include "internal.h"
static bool valid(const stmini_exti_input_t* driver) {
	return driver && driver->_self == driver &&
	       stmini_pin_owned(driver->_pin, driver) &&
	       stmini_exti_owners[driver->_pin & 15u] == driver;
}
stmini_status_t stmini_exti_input_build(
    const stmini_exti_input_config_t* config, stmini_exti_input_t* driver) {
	if (!config || !driver || !stmini_device_pin_available(config->pin) ||
	    (unsigned)config->pull > 2u || (unsigned)config->edge < 1u ||
	    (unsigned)config->edge > 3u || config->interrupt_priority >= 16u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	unsigned line = config->pin & 15u;
	uint32_t bit = 1u << line, key = stmini_lock();
	if (stmini_owner_used(driver) || stmini_exti_owners[line]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = stmini_clock_acquire(stmini_active_clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_pin_claim(config->pin, driver, false);
	if (status != STMINI_OK)
		goto fail_clock;
	status = stmini_irq_acquire(stmini_exti_irq(line),
	                            config->interrupt_priority);
	if (status != STMINI_OK)
		goto fail_pin;
#if defined(STMINI_DEVICE_STM32G473CC)
	RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
	(void)RCC->APB2ENR;
#endif
	EXTI->IMR1 &= ~bit;
	unsigned shift = (line & 3u) * 4u;
	SYSCFG->EXTICR[line >> 2u] = (SYSCFG->EXTICR[line >> 2u] &
	                              ~(15u << shift)) |
	                             ((uint32_t)(config->pin >> 4u) << shift);
	EXTI->RTSR1 = (EXTI->RTSR1 & ~bit) |
	              ((config->edge & STMINI_EXTI_RISING_EDGE) ? bit : 0u);
	EXTI->FTSR1 = (EXTI->FTSR1 & ~bit) |
	              ((config->edge & STMINI_EXTI_FALLING_EDGE) ? bit : 0u);
	stmini_clear_flags(&EXTI->PR1, &EXTI->PR1, bit);
	stmini_pin_mode(config->pin, 0u, false, config->pull, STMINI_GPIO_SPEED_LOW,
	                0u);
	*driver = (stmini_exti_input_t){._self = driver,
	                                ._clocks = stmini_active_clocks,
	                                ._pin = config->pin,
	                                ._edge = (uint8_t)config->edge};
	stmini_exti_owners[line] = driver;
	EXTI->IMR1 |= bit;
	stmini_unlock(key);
	return STMINI_OK;
fail_pin:
	stmini_pin_release(config->pin, driver);
fail_clock:
	stmini_clock_release(stmini_active_clocks);
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_exti_input_read(const stmini_exti_input_t* driver,
                                       stmini_gpio_level_t* level) {
	if (!level)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	*level = stmini_pin_read(driver->_pin) ? STMINI_GPIO_HIGH : STMINI_GPIO_LOW;
	return STMINI_OK;
}
stmini_status_t stmini_exti_input_wait_for_level(stmini_exti_input_t* driver,
                                                 stmini_gpio_level_t level,
                                                 uint32_t timeout_ms) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	if ((unsigned)level > 1u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	if (!((level == STMINI_GPIO_HIGH ? STMINI_EXTI_RISING_EDGE
	                                 : STMINI_EXTI_FALLING_EDGE) &
	      driver->_edge))
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t start = stmini_time_now_ms();
	/* The subscription remains armed. Repeated level checks close any gap
	 * between observing a level and servicing its pending edge. */
	for (;;) {
		if (stmini_pin_read(driver->_pin) == (level == STMINI_GPIO_HIGH))
			return STMINI_OK;
		if (stmini_expired(start, timeout_ms))
			return STMINI_ERROR_TIMEOUT;
		stmini_poll();
	}
}
void stmini_exti_on_irq(void) {
	uint32_t key = stmini_lock(), pending = EXTI->PR1 & EXTI->IMR1 & 0xffffu;
	for (unsigned line = 0; line < 16u; ++line)
		if ((pending & (1u << line)) && stmini_exti_owners[line]) {
			stmini_clear_flags(&EXTI->PR1, &EXTI->PR1, 1u << line);
			++stmini_exti_owners[line]->_events;
		}
	stmini_unlock(key);
}
stmini_status_t stmini_exti_input_deinit(stmini_exti_input_t* driver) {
	if (!valid(driver))
		return STMINI_ERROR_NOT_INITIALIZED;
	unsigned line = driver->_pin & 15u;
	uint32_t key = stmini_lock(), bit = 1u << line;
	EXTI->IMR1 &= ~bit;
	EXTI->RTSR1 &= ~bit;
	EXTI->FTSR1 &= ~bit;
	stmini_clear_flags(&EXTI->PR1, &EXTI->PR1, bit);
	stmini_exti_owners[line] = NULL;
	stmini_irq_release(stmini_exti_irq(line));
	stmini_pin_release(driver->_pin, driver);
	stmini_clock_release(driver->_clocks);
	driver->_self = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
