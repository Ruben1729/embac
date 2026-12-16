#include "internal.h"

static bool valid(const embac_pwm_t* driver) {
	return driver && driver->_self == driver && driver->_instance &&
	       driver->_instance->id < EMBAC_NRF_PWM_COUNT &&
	       embac_nrf_pwm_owners[driver->_instance->id] == driver;
}

embac_status_t embac_pwm_build(const embac_pwm_config_t* config,
                               embac_pwm_t* driver) {
	if (!config || !driver || !config->instance ||
	    config->instance->id >= EMBAC_NRF_PWM_COUNT ||
	    embac_nrf_pwms[config->instance->id] != config->instance ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    !embac_device_pin_available(config->pin) ||
	    !(config->instance->port_mask & (1u << EMBAC_PIN_PORT(config->pin))) ||
	    config->frequency_hz == 0u || config->frequency_hz > 1000000u ||
	    config->duty_permille > 1000u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver) ||
	    embac_nrf_pwm_owners[config->instance->id] != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_nrf_clock_acquire(config->clocks);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_pin_claim(config->pin, driver, false);
	if (status != EMBAC_OK) {
		embac_nrf_clock_release(config->clocks);
		embac_nrf_unlock(key);
		return status;
	}

	/* Base 1 MHz tick (16 MHz / 16) for clean 1 Hz..1 MHz duty resolution. */
	uint32_t top = 1000000u / config->frequency_hz;
	if (top == 0u)
		top = 1u;
	NRF_PWM_Type* regs = config->instance->regs;
	embac_nrf_pin_config(config->pin, NRF_GPIO_CNF_DIR_Output |
	                                      NRF_GPIO_CNF_INPUT_Disconnect);
	regs->ENABLE = 0u;
	regs->PRESCALER = 4u; /* DIV_16 */
	regs->COUNTERTOP = top;
	regs->PSEL_OUT0 = embac_nrf_pin_psel(config->pin);
	regs->DUTY = (top * config->duty_permille) / 1000u;
	regs->ENABLE = 1u;
	regs->TASKS_SEQSTART0 = 1u;

	*driver = (embac_pwm_t){._self = driver,
	                        ._instance = config->instance,
	                        ._clocks = config->clocks,
	                        ._pin = config->pin,
	                        ._top = top,
	                        ._duty_permille = config->duty_permille};
	embac_nrf_pwm_owners[config->instance->id] = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_pwm_set_duty_permille(embac_pwm_t* driver,
                                           uint16_t duty_permille) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (duty_permille > 1000u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	driver->_duty_permille = duty_permille;
	driver->_instance->regs->DUTY = (driver->_top * duty_permille) / 1000u;
	driver->_instance->regs->TASKS_SEQSTART0 = 1u;
	return EMBAC_OK;
}

embac_status_t embac_pwm_deinit(embac_pwm_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	NRF_PWM_Type* regs = driver->_instance->regs;
	regs->TASKS_STOP = 1u;
	regs->ENABLE = 0u;
	regs->PSEL_OUT0 = NRF_PSEL_DISCONNECTED;
	embac_nrf_pwm_owners[driver->_instance->id] = NULL;
	embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
