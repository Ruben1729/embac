#include "internal.h"

embac_status_t embac_wdt_build(const embac_wdt_config_t* config,
                               embac_wdt_t* driver) {
	if (!config || !driver || config->instance != EMBAC_WDT30 ||
	    config->timeout_ms == 0u || config->timeout_ms > 120000u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver) || embac_nrf_wdt_owner != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	NRF_WDT_Type* regs = config->instance->regs;
#ifndef EMBAC_HOST_TEST
	if ((NRF_CLOCK->LFCLK.STAT & CLOCK_LFCLK_STAT_STATE_Msk) == 0u &&
	    (NRF_CLOCK->LFCLK.RUN & CLOCK_LFCLK_RUN_STATUS_Msk) == 0u) {
		NRF_CLOCK->LFCLK.SRC =
		    (CLOCK_LFCLK_SRC_SRC_LFRC << CLOCK_LFCLK_SRC_SRC_Pos);
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
		NRF_CLOCK->TASKS_LFCLKSTART = 1u;
	}
#endif
	/* Keep WDT running across CPU sleep and debugger halt */
	regs->CONFIG = (WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos) |
	               (WDT_CONFIG_HALT_Run << WDT_CONFIG_HALT_Pos);
	/* 32.768 kHz LFCLK ticks */
	regs->CRV = (uint32_t)(((uint64_t)config->timeout_ms * 32768u) / 1000u);
	regs->RREN = WDT_RREN_RR0_Msk;
	regs->TASKS_START = WDT_TASKS_START_TASKS_START_Trigger;
	*driver = (embac_wdt_t){._self = driver,
	                        ._instance = config->instance,
	                        ._timeout_ms = config->timeout_ms};
	embac_nrf_wdt_owner = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_wdt_feed(embac_wdt_t* driver) {
	if (!driver || driver->_self != driver || embac_nrf_wdt_owner != driver)
		return EMBAC_ERROR_NOT_INITIALIZED;
	driver->_instance->regs->RR[0] = WDT_RR_RR_Reload;
	return EMBAC_OK;
}
