#include "internal.h"

static bool valid(const embac_pwm_t* driver) {
	return driver && driver->_self == driver && driver->_instance &&
	       driver->_instance->id < EMBAC_NRF_PWM_COUNT &&
	       embac_nrf_pwm_owners[driver->_instance->id] == driver;
}

static uint16_t encode_duty(uint32_t top, uint16_t duty_permille) {
	uint32_t cmp = (top * duty_permille) / 1000u;
	if (cmp > top)
		cmp = top;
	/* Bit 15 selects active-high pulse (falling edge on compare match). */
	return (uint16_t)(0x8000u | cmp);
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
	    config->duty_permille > 1000u ||
	    !embac_device_dma_memory(&driver->_seq_duty, sizeof(driver->_seq_duty)))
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
	if (top < PWM_COUNTERTOP_COUNTERTOP_Min)
		top = PWM_COUNTERTOP_COUNTERTOP_Min;
	if (top > PWM_COUNTERTOP_COUNTERTOP_Max)
		top = PWM_COUNTERTOP_COUNTERTOP_Max;

	*driver = (embac_pwm_t){._self = driver,
	                        ._instance = config->instance,
	                        ._clocks = config->clocks,
	                        ._pin = config->pin,
	                        ._top = top,
	                        ._duty_permille = config->duty_permille,
	                        ._seq_duty = encode_duty(top, config->duty_permille)};

	NRF_PWM_Type* regs = config->instance->regs;
	embac_nrf_pin_config(
	    config->pin,
	    embac_nrf_pin_cnf(GPIO_PIN_CNF_DIR_Output,
	                      GPIO_PIN_CNF_INPUT_Disconnect,
	                      GPIO_PIN_CNF_PULL_Disabled, GPIO_PIN_CNF_DRIVE0_S0,
	                      GPIO_PIN_CNF_DRIVE1_S1));
	regs->ENABLE = (PWM_ENABLE_ENABLE_Disabled << PWM_ENABLE_ENABLE_Pos);
	regs->MODE = (PWM_MODE_UPDOWN_Up << PWM_MODE_UPDOWN_Pos);
	regs->PRESCALER =
	    (PWM_PRESCALER_PRESCALER_DIV_16 << PWM_PRESCALER_PRESCALER_Pos);
	regs->COUNTERTOP = top;
	regs->DECODER = (PWM_DECODER_LOAD_Common << PWM_DECODER_LOAD_Pos) |
	                (PWM_DECODER_MODE_RefreshCount << PWM_DECODER_MODE_Pos);
	regs->LOOP = (PWM_LOOP_CNT_Disabled << PWM_LOOP_CNT_Pos);
	regs->SEQ[0].REFRESH = 0u;
	regs->SEQ[0].ENDDELAY = 0u;
	regs->PSEL.OUT[0] = embac_nrf_pin_psel(config->pin);
	regs->PSEL.OUT[1] = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.OUT[2] = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.OUT[3] = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->DMA.SEQ[0].PTR = (uint32_t)(uintptr_t)&driver->_seq_duty;
	regs->DMA.SEQ[0].MAXCNT = (uint32_t)sizeof(driver->_seq_duty);
	regs->EVENTS_SEQSTARTED[0] = 0u;
	regs->ENABLE = (PWM_ENABLE_ENABLE_Enabled << PWM_ENABLE_ENABLE_Pos);
	regs->TASKS_DMA.SEQ[0].START = 1u;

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
	driver->_seq_duty = encode_duty(driver->_top, duty_permille);
	NRF_PWM_Type* regs = driver->_instance->regs;
	regs->DMA.SEQ[0].PTR = (uint32_t)(uintptr_t)&driver->_seq_duty;
	regs->DMA.SEQ[0].MAXCNT = (uint32_t)sizeof(driver->_seq_duty);
	regs->TASKS_DMA.SEQ[0].START = 1u;
	return EMBAC_OK;
}

embac_status_t embac_pwm_deinit(embac_pwm_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	NRF_PWM_Type* regs = driver->_instance->regs;
	regs->TASKS_STOP = 1u;
	regs->ENABLE = (PWM_ENABLE_ENABLE_Disabled << PWM_ENABLE_ENABLE_Pos);
	regs->PSEL.OUT[0] = EMBAC_NRF_PSEL_DISCONNECTED;
	embac_nrf_pwm_owners[driver->_instance->id] = NULL;
	embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
