#include "internal.h"

static bool valid(const embac_adc_t* driver) {
	return driver && driver->_self == driver && embac_nrf_adc_owner == driver;
}

embac_status_t embac_adc_build(const embac_adc_config_t* config,
                               embac_adc_t* driver) {
	if (!config || !driver || config->instance != EMBAC_SAADC ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    !embac_device_pin_available(config->pin) ||
	    (config->resolution_bits != 8u && config->resolution_bits != 10u &&
	     config->resolution_bits != 12u && config->resolution_bits != 14u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver) || embac_nrf_adc_owner != NULL) {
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

	NRF_SAADC_Type* regs = config->instance->regs;
	regs->RESOLUTION = (config->resolution_bits - 8u) / 2u;
	regs->CH0_PSELP = embac_nrf_pin_psel(config->pin) + 1u;
	regs->ENABLE = 1u;

	*driver = (embac_adc_t){._self = driver,
	                        ._instance = config->instance,
	                        ._clocks = config->clocks,
	                        ._pin = config->pin,
	                        ._resolution_bits = config->resolution_bits};
	embac_nrf_adc_owner = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_adc_read_raw(embac_adc_t* driver, uint16_t* raw,
                                  uint32_t timeout_ms) {
	if (!raw)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	NRF_SAADC_Type* regs = driver->_instance->regs;
	int16_t sample = 0;
	regs->EVENTS_END = 0u;
	regs->RESULT_PTR = (uint32_t)(uintptr_t)&sample;
	regs->RESULT_MAXCNT = 1u;
	regs->TASKS_START = 1u;
	regs->TASKS_SAMPLE = 1u;
	status = embac_nrf_wait_nonzero(&regs->EVENTS_END, embac_time_now_ms(),
	                                timeout_ms);
	regs->TASKS_STOP = 1u;
	if (status != EMBAC_OK)
		return status;
#ifdef EMBAC_HOST_TEST
	*raw = (uint16_t)regs->SAMPLE_VALUE;
#else
	*raw = sample < 0 ? 0u : (uint16_t)sample;
#endif
	return EMBAC_OK;
}

embac_status_t embac_adc_deinit(embac_adc_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	driver->_instance->regs->ENABLE = 0u;
	embac_nrf_adc_owner = NULL;
	embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
