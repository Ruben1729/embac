#include "internal.h"

static bool valid(const embac_gpio_t* driver, uint8_t mode) {
	return driver && driver->_self == driver && driver->_mode == mode &&
	       embac_nrf_pin_owned(driver->_pin, driver);
}

static uint32_t pull_bits(embac_gpio_pull_t pull) {
	if (pull == EMBAC_GPIO_PULL_UP)
		return GPIO_PIN_CNF_PULL_Pullup;
	if (pull == EMBAC_GPIO_PULL_DOWN)
		return GPIO_PIN_CNF_PULL_Pulldown;
	return GPIO_PIN_CNF_PULL_Disabled;
}

static uint32_t build_cnf(uint8_t mode, embac_gpio_pull_t pull,
                          embac_gpio_speed_t speed) {
	bool high = speed >= EMBAC_GPIO_SPEED_HIGH;
	uint32_t dir = mode ? GPIO_PIN_CNF_DIR_Output : GPIO_PIN_CNF_DIR_Input;
	uint32_t input = mode == 1u ? GPIO_PIN_CNF_INPUT_Disconnect
	                            : GPIO_PIN_CNF_INPUT_Connect;
	uint32_t drive0 = high ? GPIO_PIN_CNF_DRIVE0_H0 : GPIO_PIN_CNF_DRIVE0_S0;
	uint32_t drive1 = mode == 2u ? GPIO_PIN_CNF_DRIVE1_D1
	                             : (high ? GPIO_PIN_CNF_DRIVE1_H1
	                                     : GPIO_PIN_CNF_DRIVE1_S1);
	return embac_nrf_pin_cnf(dir, input, pull_bits(pull), drive0, drive1);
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
	embac_nrf_pin_config(config->pin,
	                     build_cnf(mode, config->pull, config->speed));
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
