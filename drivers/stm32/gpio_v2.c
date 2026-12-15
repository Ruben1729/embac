#include "internal.h"

static bool valid(const embac_gpio_t* driver, uint8_t mode) {
	return driver && driver->_self == driver && driver->_mode == mode &&
	       embac_pin_owned(driver->_pin, driver);
}
static embac_status_t build(const embac_gpio_config_t* config,
                             embac_gpio_t* driver, uint8_t mode) {
	if (!config || !driver || config->_mode != mode ||
	    (unsigned)config->pull > 2u || (unsigned)config->speed > 3u ||
	    (unsigned)config->initial_level > 1u ||
	    (unsigned)config->initial_state > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_lock();
	if (embac_owner_used(driver)) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_clock_acquire(embac_active_clocks);
	if (status != EMBAC_OK) {
		embac_unlock(key);
		return status;
	}
	status = embac_pin_claim(config->pin, driver, false);
	if (status != EMBAC_OK) {
		embac_clock_release(embac_active_clocks);
		embac_unlock(key);
		return status;
	}
	if (mode)
		embac_pin_write(config->pin,
		                 mode == 2u
		                     ? config->initial_state == EMBAC_GPIO_RELEASED
		                     : config->initial_level == EMBAC_GPIO_HIGH);
	embac_pin_mode(config->pin, mode ? 1u : 0u, mode == 2u, config->pull,
	                config->speed, 0u);
	*driver = (embac_gpio_t){._self = driver,
	                          ._clocks = embac_active_clocks,
	                          ._pin = config->pin,
	                          ._mode = mode};
	embac_unlock(key);
	return EMBAC_OK;
}
static embac_status_t deinit(embac_gpio_t* driver, uint8_t mode) {
	if (!valid(driver, mode))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_lock();
	embac_pin_release(driver->_pin, driver);
	embac_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_unlock(key);
	return EMBAC_OK;
}
embac_status_t embac_gpio_input_build(
    const embac_gpio_input_config_t* config, embac_gpio_input_t* driver) {
	return build(config, driver, 0u);
}
embac_status_t embac_gpio_output_build(
    const embac_gpio_output_config_t* config, embac_gpio_output_t* driver) {
	return build(config, driver, 1u);
}
embac_status_t embac_gpio_open_drain_build(
    const embac_gpio_open_drain_config_t* config,
    embac_gpio_open_drain_t* driver) {
	return build(config, driver, 2u);
}
embac_status_t embac_gpio_input_deinit(embac_gpio_input_t* driver) {
	return deinit(driver, 0u);
}
embac_status_t embac_gpio_output_deinit(embac_gpio_output_t* driver) {
	return deinit(driver, 1u);
}
embac_status_t embac_gpio_open_drain_deinit(
    embac_gpio_open_drain_t* driver) {
	return deinit(driver, 2u);
}
embac_status_t embac_gpio_input_read(const embac_gpio_input_t* driver,
                                       embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 0u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}
embac_status_t embac_gpio_output_write(embac_gpio_output_t* driver,
                                         embac_gpio_level_t level) {
	if ((unsigned)level > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_pin_write(driver->_pin, level == EMBAC_GPIO_HIGH);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_drive_low(
    embac_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_pin_write(driver->_pin, false);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_release(
    embac_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_pin_write(driver->_pin, true);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_read(
    const embac_gpio_open_drain_t* driver, embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}
