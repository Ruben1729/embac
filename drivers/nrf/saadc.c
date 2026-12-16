#include "internal.h"

static bool valid(const embac_adc_t* driver) {
	return driver && driver->_self == driver && embac_nrf_adc_owner == driver;
}

static uint32_t resolution_val(uint8_t bits) {
	switch (bits) {
		case 8u:
			return SAADC_RESOLUTION_VAL_8bit;
		case 10u:
			return SAADC_RESOLUTION_VAL_10bit;
		case 12u:
			return SAADC_RESOLUTION_VAL_12bit;
		default:
			return SAADC_RESOLUTION_VAL_14bit;
	}
}

embac_status_t embac_adc_build(const embac_adc_config_t* config,
                               embac_adc_t* driver) {
	if (!config || !driver || config->instance != EMBAC_SAADC ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    (config->pin != EMBAC_PIN_NONE &&
	     !embac_device_pin_available(config->pin)) ||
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
	if (config->pin != EMBAC_PIN_NONE) {
		status = embac_nrf_pin_claim(config->pin, driver, false);
		if (status != EMBAC_OK) {
			embac_nrf_clock_release(config->clocks);
			embac_nrf_unlock(key);
			return status;
		}
	}

	NRF_SAADC_Type* regs = config->instance->regs;
	regs->ENABLE = SAADC_ENABLE_ENABLE_Disabled;
	regs->RESOLUTION =
	    (resolution_val(config->resolution_bits) << SAADC_RESOLUTION_VAL_Pos);
	regs->OVERSAMPLE = SAADC_OVERSAMPLE_OVERSAMPLE_Bypass;
	regs->CH[0].PSELN = 0u;
	if (config->pin == EMBAC_PIN_NONE) {
		regs->CH[0].PSELP =
		    (SAADC_CH_PSELP_CONNECT_Internal << SAADC_CH_PSELP_CONNECT_Pos) |
		    (SAADC_CH_PSELP_INTERNAL_Vdd << SAADC_CH_PSELP_INTERNAL_Pos);
	} else {
		uint32_t pin = EMBAC_PIN_INDEX(config->pin);
		uint32_t port = EMBAC_PIN_PORT(config->pin);
		regs->CH[0].PSELP =
		    ((pin << SAADC_CH_PSELP_PIN_Pos) & SAADC_CH_PSELP_PIN_Msk) |
		    ((port << SAADC_CH_PSELP_PORT_Pos) & SAADC_CH_PSELP_PORT_Msk) |
		    (SAADC_CH_PSELP_CONNECT_AnalogInput << SAADC_CH_PSELP_CONNECT_Pos);
	}
	regs->CH[0].CONFIG =
	    (SAADC_CH_CONFIG_CHOPPING_Disabled << SAADC_CH_CONFIG_CHOPPING_Pos) |
	    (SAADC_CH_CONFIG_GAIN_Gain2_8 << SAADC_CH_CONFIG_GAIN_Pos) |
	    (SAADC_CH_CONFIG_REFSEL_Internal << SAADC_CH_CONFIG_REFSEL_Pos) |
	    (SAADC_CH_CONFIG_MODE_SE << SAADC_CH_CONFIG_MODE_Pos) |
	    (0x4fu << SAADC_CH_CONFIG_TACQ_Pos) |
	    (0x2u << SAADC_CH_CONFIG_TCONV_Pos);
	regs->ENABLE = SAADC_ENABLE_ENABLE_Enabled;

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
	uint32_t start = embac_time_now_ms();
	regs->EVENTS_STARTED = 0u;
	regs->EVENTS_END = 0u;
	regs->EVENTS_STOPPED = 0u;
	regs->RESULT.PTR = (uint32_t)(uintptr_t)&sample;
	regs->RESULT.MAXCNT = (uint32_t)sizeof(sample);
	regs->TASKS_START = 1u;
	status =
	    embac_nrf_wait_nonzero(&regs->EVENTS_STARTED, start, timeout_ms);
	if (status == EMBAC_OK) {
		regs->TASKS_SAMPLE = 1u;
		status = embac_nrf_wait_nonzero(&regs->EVENTS_END, start, timeout_ms);
	}
	regs->TASKS_STOP = 1u;
	(void)embac_nrf_wait_nonzero(&regs->EVENTS_STOPPED, embac_time_now_ms(),
	                             10u);
	if (status != EMBAC_OK)
		return status;
#ifdef EMBAC_HOST_TEST
	*raw = embac_fake_nrf_saadc_sample < 0 ? 0u
	                                       : (uint16_t)embac_fake_nrf_saadc_sample;
#else
	*raw = sample < 0 ? 0u : (uint16_t)sample;
#endif
	return EMBAC_OK;
}

embac_status_t embac_adc_deinit(embac_adc_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	driver->_instance->regs->ENABLE = SAADC_ENABLE_ENABLE_Disabled;
	driver->_instance->regs->CH[0].PSELP = 0u;
	embac_nrf_adc_owner = NULL;
	if (driver->_pin != EMBAC_PIN_NONE)
		embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
