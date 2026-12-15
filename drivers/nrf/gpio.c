#include "internal.h"

static bool valid(const embac_gpio_t* driver, uint8_t mode) {
	return driver && driver->_self == driver && driver->_mode == mode &&
	       embac_nrf_pin_owned(driver->_pin, driver);
}

static uint32_t pull_bits(embac_gpio_pull_t pull) {
	if (pull == EMBAC_GPIO_PULL_UP)
		return NRF_GPIO_CNF_PULL_Pullup;
	if (pull == EMBAC_GPIO_PULL_DOWN)
		return NRF_GPIO_CNF_PULL_Pulldown;
	return NRF_GPIO_CNF_PULL_Disabled;
}

static uint32_t drive_bits(uint8_t mode, embac_gpio_speed_t speed) {
	bool high = speed >= EMBAC_GPIO_SPEED_HIGH;
	if (mode == 2u)
		return high ? NRF_GPIO_CNF_DRIVE_H0D1 : NRF_GPIO_CNF_DRIVE_S0D1;
	return high ? NRF_GPIO_CNF_DRIVE_H0H1 : NRF_GPIO_CNF_DRIVE_S0S1;
}

static embac_status_t build(const embac_gpio_config_t* config,
                            embac_gpio_t* driver, uint8_t mode) {
	if (!config || !driver || config->_mode != mode ||
	    (unsigned)config->pull > 2u || (unsigned)config->speed > 3u ||
	    (unsigned)config->initial_level > 1u ||
	    (unsigned)config->initial_state > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver)) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_nrf_clock_acquire(embac_nrf_active_clocks);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_pin_claim(config->pin, driver, false);
	if (status != EMBAC_OK) {
		embac_nrf_clock_release(embac_nrf_active_clocks);
		embac_nrf_unlock(key);
		return status;
	}
	if (mode)
		embac_nrf_pin_write(config->pin,
		                    mode == 2u
		                        ? config->initial_state ==
		                              EMBAC_GPIO_RELEASED
		                        : config->initial_level == EMBAC_GPIO_HIGH);
	uint32_t cnf =
	    (mode ? NRF_GPIO_CNF_DIR_Output : NRF_GPIO_CNF_DIR_Input) |
	    (mode == 1u ? NRF_GPIO_CNF_INPUT_Disconnect
	                : NRF_GPIO_CNF_INPUT_Connect) |
	    pull_bits(config->pull) | drive_bits(mode, config->speed);
	embac_nrf_pin_config(config->pin, cnf);
	*driver = (embac_gpio_t){._self = driver,
	                         ._clocks = embac_nrf_active_clocks,
	                         ._pin = config->pin,
	                         ._mode = mode};
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

static embac_status_t deinit(embac_gpio_t* driver, uint8_t mode) {
	if (!valid(driver, mode))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_gpio_input_build(const embac_gpio_input_config_t* config,
                                      embac_gpio_input_t* driver) {
	return build(config, driver, 0u);
}
embac_status_t embac_gpio_output_build(const embac_gpio_output_config_t* config,
                                       embac_gpio_output_t* driver) {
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
embac_status_t embac_gpio_open_drain_deinit(embac_gpio_open_drain_t* driver) {
	return deinit(driver, 2u);
}
embac_status_t embac_gpio_input_read(const embac_gpio_input_t* driver,
                                     embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 0u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_nrf_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH
	                                          : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}
embac_status_t embac_gpio_output_write(embac_gpio_output_t* driver,
                                       embac_gpio_level_t level) {
	if ((unsigned)level > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_nrf_pin_write(driver->_pin, level == EMBAC_GPIO_HIGH);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_drive_low(
    embac_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_nrf_pin_write(driver->_pin, false);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_release(embac_gpio_open_drain_t* driver) {
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_nrf_pin_write(driver->_pin, true);
	return EMBAC_OK;
}
embac_status_t embac_gpio_open_drain_read(const embac_gpio_open_drain_t* driver,
                                          embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_nrf_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH
	                                          : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}
