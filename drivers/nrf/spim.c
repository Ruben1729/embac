#include "internal.h"

static bool valid(const embac_spi_controller_t* driver) {
	return driver && driver->_self == driver && driver->_instance &&
	       driver->_instance->id < EMBAC_NRF_SPI_COUNT &&
	       embac_nrf_spi_owners[driver->_instance->id] == driver;
}

static bool instance_valid(embac_spi_instance_t instance) {
	for (unsigned i = 0; i < EMBAC_NRF_SPI_COUNT; ++i)
		if (embac_nrf_spis[i] == instance)
			return true;
	return false;
}

embac_status_t embac_spi_controller_build(
    const embac_spi_controller_config_t* config,
    embac_spi_controller_t* driver) {
	if (!config || !driver || !instance_valid(config->instance) ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    config->sck_pin == EMBAC_PIN_NONE ||
	    (config->mosi_pin == EMBAC_PIN_NONE &&
	     config->miso_pin == EMBAC_PIN_NONE) ||
	    config->frequency_hz == 0u || (unsigned)config->mode > 3u ||
	    (unsigned)config->bit_order > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	embac_pin_t pins[3] = {config->sck_pin, config->mosi_pin, config->miso_pin};
	for (unsigned i = 0; i < 3u; ++i) {
		if (pins[i] == EMBAC_PIN_NONE)
			continue;
		if (!embac_device_pin_available(pins[i]) ||
		    !(config->instance->port_mask & (1u << EMBAC_PIN_PORT(pins[i]))))
			return EMBAC_ERROR_INVALID_CONFIGURATION;
		for (unsigned j = i + 1u; j < 3u; ++j)
			if (pins[j] == pins[i])
				return EMBAC_ERROR_INVALID_CONFIGURATION;
	}

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver) ||
	    embac_nrf_spi_owners[config->instance->id] != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status =
	    embac_nrf_slot_claim(config->instance->slot, driver);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_clock_acquire(config->clocks);
	if (status != EMBAC_OK)
		goto fail_slot;

	embac_pin_t claimed[3];
	uint8_t claimed_count = 0u;
	for (unsigned i = 0; i < 3u; ++i) {
		if (pins[i] == EMBAC_PIN_NONE)
			continue;
		status = embac_nrf_pin_claim(pins[i], driver, false);
		if (status != EMBAC_OK)
			goto fail_pins;
		claimed[claimed_count++] = pins[i];
	}

	NRF_SPIM_Type* regs = config->instance->regs;
	regs->ENABLE = SPIM_ENABLE_ENABLE_Disabled;
	regs->PSEL.SCK = embac_nrf_pin_psel(config->sck_pin);
	regs->PSEL.MOSI = config->mosi_pin != EMBAC_PIN_NONE
	                      ? embac_nrf_pin_psel(config->mosi_pin)
	                      : EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.MISO = config->miso_pin != EMBAC_PIN_NONE
	                      ? embac_nrf_pin_psel(config->miso_pin)
	                      : EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.CSN = EMBAC_NRF_PSEL_DISCONNECTED;
	uint32_t drive0 = config->frequency_hz >= 16000000u
	                      ? GPIO_PIN_CNF_DRIVE0_E0
	                      : GPIO_PIN_CNF_DRIVE0_H0;
	uint32_t drive1 = config->frequency_hz >= 16000000u
	                      ? GPIO_PIN_CNF_DRIVE1_E1
	                      : GPIO_PIN_CNF_DRIVE1_H1;
	uint32_t sck_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Output, GPIO_PIN_CNF_INPUT_Connect,
	    GPIO_PIN_CNF_PULL_Disabled, drive0, drive1);
	uint32_t out_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Output, GPIO_PIN_CNF_INPUT_Disconnect,
	    GPIO_PIN_CNF_PULL_Disabled, drive0, drive1);
	uint32_t in_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Input, GPIO_PIN_CNF_INPUT_Connect,
	    GPIO_PIN_CNF_PULL_Disabled, GPIO_PIN_CNF_DRIVE0_S0,
	    GPIO_PIN_CNF_DRIVE1_S1);
	embac_nrf_pin_config(config->sck_pin, sck_cnf);
	if (config->mosi_pin != EMBAC_PIN_NONE)
		embac_nrf_pin_config(config->mosi_pin, out_cnf);
	if (config->miso_pin != EMBAC_PIN_NONE)
		embac_nrf_pin_config(config->miso_pin, in_cnf);
#ifndef EMBAC_HOST_TEST
	if (regs == NRF_SPIM00 && config->frequency_hz >= 16000000u)
		NRF_GPIOHSPADCTRL->BIAS = GPIOHSPADCTRL_BIAS_HSBIAS_Max;
#endif

	uint32_t scfg = 0u;
	if (config->bit_order == EMBAC_SPI_LSB_FIRST)
		scfg |= (SPIM_CONFIG_ORDER_LsbFirst << SPIM_CONFIG_ORDER_Pos);
	if (config->mode == EMBAC_SPI_MODE_1 || config->mode == EMBAC_SPI_MODE_3)
		scfg |= (SPIM_CONFIG_CPHA_Trailing << SPIM_CONFIG_CPHA_Pos);
	if (config->mode == EMBAC_SPI_MODE_2 || config->mode == EMBAC_SPI_MODE_3)
		scfg |= (SPIM_CONFIG_CPOL_ActiveLow << SPIM_CONFIG_CPOL_Pos);
	uint32_t core_hz = config->instance->core_hz == 128000000u
	                       ? embac_clocks_system_hz(config->clocks)
	                       : config->instance->core_hz;
	uint32_t divisor =
	    (core_hz + config->frequency_hz - 1u) / config->frequency_hz;
	if (divisor < config->instance->min_divisor)
		divisor = config->instance->min_divisor;
	if ((divisor & 1u) != 0u)
		++divisor;
	if (divisor > SPIM_PRESCALER_DIVISOR_Max)
		divisor = SPIM_PRESCALER_DIVISOR_Max;
	regs->PRESCALER = (divisor << SPIM_PRESCALER_DIVISOR_Pos) &
	                  SPIM_PRESCALER_DIVISOR_Msk;
	regs->CONFIG = scfg;
#ifndef EMBAC_HOST_TEST
	if (regs == NRF_SPIM00)
		*(volatile uint32_t*)((uintptr_t)regs + 0xC04u) = 0x2u;
#endif
	regs->ENABLE = SPIM_ENABLE_ENABLE_Enabled;

	*driver = (embac_spi_controller_t){._self = driver,
	                                   ._instance = config->instance,
	                                   ._clocks = config->clocks,
	                                   ._pin_count = claimed_count};
	for (uint8_t i = 0; i < claimed_count; ++i)
		driver->_pins[i] = claimed[i];
	embac_nrf_spi_owners[config->instance->id] = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;

fail_pins:
	for (uint8_t i = 0; i < claimed_count; ++i)
		embac_nrf_pin_release(claimed[i], driver);
	embac_nrf_clock_release(config->clocks);
fail_slot:
	embac_nrf_slot_release(config->instance->slot, driver);
	embac_nrf_unlock(key);
	return status;
}

embac_status_t embac_spi_controller_transfer(embac_spi_controller_t* driver,
                                             const uint8_t* tx, uint8_t* rx,
                                             size_t length,
                                             uint32_t timeout_ms) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_busy)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (length > 0x7fffu || (length && !tx && !rx) ||
	    (length && tx && !embac_device_dma_memory(tx, length)) ||
	    (length && rx && !embac_device_dma_memory(rx, length)))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	if (!length)
		return EMBAC_OK;

	NRF_SPIM_Type* regs = driver->_instance->regs;
	driver->_busy = true;
	regs->EVENTS_END = 0u;
	(void)regs->EVENTS_END;
	regs->DMA.TX.PTR = tx ? (uint32_t)(uintptr_t)tx : 0u;
	regs->DMA.TX.MAXCNT = tx ? (uint32_t)length : 0u;
	regs->DMA.RX.PTR = rx ? (uint32_t)(uintptr_t)rx : 0u;
	regs->DMA.RX.MAXCNT = rx ? (uint32_t)length : 0u;
#ifndef EMBAC_HOST_TEST
	*(volatile uint32_t*)((uintptr_t)regs + 0xC80u) = 0x82u;
#endif
	regs->TASKS_START = 1u;
	status = embac_nrf_wait_nonzero(&regs->EVENTS_END, embac_time_now_ms(),
	                                timeout_ms);
#ifndef EMBAC_HOST_TEST
	*(volatile uint32_t*)((uintptr_t)regs + 0xC80u) = 0u;
#endif
	if (status != EMBAC_OK)
		regs->TASKS_STOP = 1u;
	driver->_busy = false;
	return status;
}

embac_status_t embac_spi_controller_deinit(embac_spi_controller_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	if (driver->_busy) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	NRF_SPIM_Type* regs = driver->_instance->regs;
	regs->ENABLE = SPIM_ENABLE_ENABLE_Disabled;
#ifndef EMBAC_HOST_TEST
	if (regs == NRF_SPIM00)
		*(volatile uint32_t*)((uintptr_t)regs + 0xC04u) = 0u;
#endif
	regs->PSEL.SCK = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.MOSI = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.MISO = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.CSN = EMBAC_NRF_PSEL_DISCONNECTED;
	embac_nrf_spi_owners[driver->_instance->id] = NULL;
	embac_nrf_slot_release(driver->_instance->slot, driver);
	for (uint8_t i = 0; i < driver->_pin_count; ++i)
		embac_nrf_pin_release(driver->_pins[i], driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
