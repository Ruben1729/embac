#include "internal.h"

static bool valid(const stmini_gpio_t* driver, uint8_t mode) {
	return driver && driver->_self == driver && driver->_mode == mode &&
	       stmini_pin_owned(driver->_pin, driver);
}
static stmini_status_t build(const stmini_gpio_config_t* config,
                             stmini_gpio_t* driver, uint8_t mode) {
	if (!config || !driver || config->_mode != mode ||
	    (unsigned)config->pull > 2u || (unsigned)config->speed > 3u ||
	    (unsigned)config->initial_level > 1u ||
	    (unsigned)config->initial_state > 1u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	uint32_t key = stmini_lock();
	if (stmini_owner_used(driver)) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = stmini_clock_acquire(stmini_active_clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_pin_claim(config->pin, driver, false);
	if (status != STMINI_OK) {
		stmini_clock_release(stmini_active_clocks);
		stmini_unlock(key);
		return status;
	}
	if (mode)
		stmini_pin_write(config->pin,
		                 mode == 2u
		                     ? config->initial_state == STMINI_GPIO_RELEASED
		                     : config->initial_level == STMINI_GPIO_HIGH);
	stmini_pin_mode(config->pin, mode ? 1u : 0u, mode == 2u, config->pull,
	                config->speed, 0u);
	*driver = (stmini_gpio_t){._self = driver,
	                          ._clocks = stmini_active_clocks,
	                          ._pin = config->pin,
	                          ._mode = mode};
	stmini_unlock(key);
	return STMINI_OK;
}
static stmini_status_t deinit(stmini_gpio_t* driver, uint8_t mode) {
	if (!valid(driver, mode))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	stmini_pin_release(driver->_pin, driver);
	stmini_clock_release(driver->_clocks);
	driver->_self = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_gpio_input_build(
    const stmini_gpio_input_config_t* config, stmini_gpio_input_t* driver) {
	return build(config, driver, 0u);
}
stmini_status_t stmini_gpio_output_build(
    const stmini_gpio_output_config_t* config, stmini_gpio_output_t* driver) {
	return build(config, driver, 1u);
}
stmini_status_t stmini_gpio_open_drain_build(
    const stmini_gpio_open_drain_config_t* config,
    stmini_gpio_open_drain_t* driver) {
	return build(config, driver, 2u);
}
stmini_status_t stmini_gpio_input_deinit(stmini_gpio_input_t* driver) {
	return deinit(driver, 0u);
}
stmini_status_t stmini_gpio_output_deinit(stmini_gpio_output_t* driver) {
	return deinit(driver, 1u);
}
stmini_status_t stmini_gpio_open_drain_deinit(
    stmini_gpio_open_drain_t* driver) {
	return deinit(driver, 2u);
}
stmini_status_t stmini_gpio_input_read(const stmini_gpio_input_t* driver,
                                       stmini_gpio_level_t* level) {
	if (!level)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 0u))
		return STMINI_ERROR_NOT_INITIALIZED;
	*level = stmini_pin_read(driver->_pin) ? STMINI_GPIO_HIGH : STMINI_GPIO_LOW;
	return STMINI_OK;
}
stmini_status_t stmini_gpio_output_write(stmini_gpio_output_t* driver,
                                         stmini_gpio_level_t level) {
	if ((unsigned)level > 1u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_pin_write(driver->_pin, level == STMINI_GPIO_HIGH);
	return STMINI_OK;
}
stmini_status_t stmini_gpio_open_drain_drive_low(
    stmini_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_pin_write(driver->_pin, false);
	return STMINI_OK;
}
stmini_status_t stmini_gpio_open_drain_release(
    stmini_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_pin_write(driver->_pin, true);
	return STMINI_OK;
}
stmini_status_t stmini_gpio_open_drain_read(
    const stmini_gpio_open_drain_t* driver, stmini_gpio_level_t* level) {
	if (!level)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 2u))
		return STMINI_ERROR_NOT_INITIALIZED;
	*level = stmini_pin_read(driver->_pin) ? STMINI_GPIO_HIGH : STMINI_GPIO_LOW;
	return STMINI_OK;
}
