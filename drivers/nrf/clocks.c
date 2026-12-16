#include "internal.h"

static bool clock_fault;

static void release_pins(const embac_clocks_config_t* config,
                         const void* owner) {
	if (config->lse_crystal_hz) {
		embac_nrf_pin_release(embac_nrf_lfxo_pins[0], owner);
		embac_nrf_pin_release(embac_nrf_lfxo_pins[1], owner);
	}
}

#ifndef EMBAC_HOST_TEST
static void configure_hfxo_intcap(void) {
	uint32_t trim = NRF_FICR_NS->XOSC32MTRIM;
	if (trim == 0xFFFFFFFFUL || trim == 0u)
		return;
	uint32_t slope_field =
	    (trim & FICR_XOSC32MTRIM_SLOPE_Msk) >> FICR_XOSC32MTRIM_SLOPE_Pos;
	uint32_t slope_mask =
	    FICR_XOSC32MTRIM_SLOPE_Msk >> FICR_XOSC32MTRIM_SLOPE_Pos;
	uint32_t slope_sign = slope_mask - (slope_mask >> 1u);
	int32_t slope =
	    (int32_t)(slope_field ^ slope_sign) - (int32_t)slope_sign;
	uint32_t offset =
	    (trim & FICR_XOSC32MTRIM_OFFSET_Msk) >> FICR_XOSC32MTRIM_OFFSET_Pos;
	/* 15.0 pF (15000 fF) internal load capacitance for nRF54L HFXO */
	uint32_t mid =
	    (((15000UL - 5500UL) * (uint32_t)(slope + 791)) +
	     (offset << 2u) * 1000UL) >>
	    8u;
	uint32_t cap = mid / 1000UL + ((mid % 1000UL >= 500UL) ? 1UL : 0UL);
	NRF_OSCILLATORS->XOSC32M.CONFIG.INTCAP =
	    cap & OSCILLATORS_XOSC32M_CONFIG_INTCAP_VAL_Msk;
}

static void configure_lfxo_intcap(void) {
	NRF_OSCILLATORS->XOSC32KI.BYPASS =
	    OSCILLATORS_XOSC32KI_BYPASS_BYPASS_Disabled;
	uint32_t trim = NRF_FICR_NS->XOSC32KTRIM;
	if (trim == 0xFFFFFFFFUL || trim == 0u)
		return;
	uint32_t slope_field =
	    (trim & FICR_XOSC32KTRIM_SLOPE_Msk) >> FICR_XOSC32KTRIM_SLOPE_Pos;
	uint32_t slope_mask =
	    FICR_XOSC32KTRIM_SLOPE_Msk >> FICR_XOSC32KTRIM_SLOPE_Pos;
	uint32_t slope_sign = slope_mask - (slope_mask >> 1u);
	int32_t slope =
	    (int32_t)(slope_field ^ slope_sign) - (int32_t)slope_sign;
	uint32_t offset =
	    (trim & FICR_XOSC32KTRIM_OFFSET_Msk) >> FICR_XOSC32KTRIM_OFFSET_Pos;
	/* 17.0 pF (17000 fF) internal load capacitance for nRF54L LFXO */
	uint32_t mid = (2UL * 17000UL - 12000UL) * (uint32_t)(slope + 392) +
	               (offset << 3u) * 1000UL;
	uint32_t cap =
	    mid / 512000UL + ((mid % 512000UL >= 256000UL) ? 1UL : 0UL);
	NRF_OSCILLATORS->XOSC32KI.INTCAP =
	    cap & OSCILLATORS_XOSC32KI_INTCAP_VAL_Msk;
}

static void lfclk_stop_sync(void) {
	if ((NRF_CLOCK->LFCLK.STAT & CLOCK_LFCLK_STAT_STATE_Msk) != 0u ||
	    (NRF_CLOCK->LFCLK.RUN & CLOCK_LFCLK_RUN_STATUS_Msk) != 0u) {
		NRF_CLOCK->TASKS_LFCLKSTOP = 1u;
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
		for (uint32_t spin = 0u;
		     spin < 500000u &&
		     ((NRF_CLOCK->LFCLK.STAT & CLOCK_LFCLK_STAT_STATE_Msk) != 0u ||
		      (NRF_CLOCK->LFCLK.RUN & CLOCK_LFCLK_RUN_STATUS_Msk) != 0u);
		     ++spin) {
		}
	}
}

static void lfclk_restore_lfrc(void) {
	lfclk_stop_sync();
	NRF_CLOCK->LFCLK.SRC =
	    (CLOCK_LFCLK_SRC_SRC_LFRC << CLOCK_LFCLK_SRC_SRC_Pos);
	NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
	(void)NRF_CLOCK->EVENTS_LFCLKSTARTED;
	NRF_CLOCK->TASKS_LFCLKSTART = 1u;
	for (uint32_t spin = 0u;
	     spin < 500000u && NRF_CLOCK->EVENTS_LFCLKSTARTED == 0u; ++spin) {
	}
}
#endif

embac_status_t embac_clocks_build(const embac_clocks_config_t* config,
                                  embac_clocks_t* clocks) {
	if (clock_fault)
		return EMBAC_ERROR_IO;
	if (!config || !clocks || config->instance != EMBAC_CLOCKS ||
	    (unsigned)config->system_source > 2u || config->ahb_divider != 1u ||
	    config->apb1_divider != 1u || config->apb2_divider != 1u ||
	    (config->hse_crystal_hz && config->hse_crystal_hz != 32000000u) ||
	    (config->lse_crystal_hz && config->lse_crystal_hz != 32768u) ||
	    (config->system_source == EMBAC_CLOCK_SOURCE_EXTERNAL_CRYSTAL &&
	     config->hse_crystal_hz != 32000000u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	uint32_t target_hz = config->target_system_hz;
	if (target_hz == 0u) {
		target_hz = config->system_source == EMBAC_CLOCK_SOURCE_PLL
		                ? 128000000u
		                : 64000000u;
	}
	if (target_hz != 64000000u && target_hz != 128000000u)
		return EMBAC_ERROR_UNSUPPORTED;

	embac_status_t status = embac_nrf_timeout_valid(config->startup_timeout_ms);
	if (status != EMBAC_OK)
		return status;

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_active_clocks || embac_nrf_owner_used(clocks)) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_nrf_active_clocks = clocks;
	if (config->lse_crystal_hz) {
		status = embac_nrf_pin_claim(embac_nrf_lfxo_pins[0], clocks, false);
		if (status != EMBAC_OK)
			goto claim_failed;
		status = embac_nrf_pin_claim(embac_nrf_lfxo_pins[1], clocks, false);
		if (status != EMBAC_OK)
			goto claim_failed;
	}
	embac_nrf_unlock(key);

	uint32_t start = embac_time_now_ms();
	uint32_t pll_val =
	    target_hz == 128000000u
	        ? (OSCILLATORS_PLL_FREQ_FREQ_CK128M << OSCILLATORS_PLL_FREQ_FREQ_Pos)
	        : (OSCILLATORS_PLL_FREQ_FREQ_CK64M << OSCILLATORS_PLL_FREQ_FREQ_Pos);
	uint32_t old_pll = NRF_OSCILLATORS->PLL.FREQ;

	if (config->hse_crystal_hz) {
#ifndef EMBAC_HOST_TEST
		if ((NRF_CLOCK->XO.STAT & CLOCK_XO_STAT_STATE_Msk) == 0u) {
			configure_hfxo_intcap();
			NRF_CLOCK->EVENTS_XOSTARTED = 0u;
			(void)NRF_CLOCK->EVENTS_XOSTARTED;
			NRF_CLOCK->TASKS_XOSTART = 1u;
			while (NRF_CLOCK->EVENTS_XOSTARTED == 0u &&
			       (NRF_CLOCK->XO.STAT & CLOCK_XO_STAT_STATE_Msk) == 0u) {
				if (embac_nrf_expired(start, config->startup_timeout_ms)) {
					status = EMBAC_ERROR_TIMEOUT;
					goto hardware_failed;
				}
				embac_nrf_poll();
			}
		}
#else
		NRF_CLOCK->EVENTS_XOSTARTED = 0u;
		NRF_CLOCK->TASKS_XOSTART = 1u;
		status = embac_nrf_wait_nonzero(&NRF_CLOCK->EVENTS_XOSTARTED, start,
		                                config->startup_timeout_ms);
		if (status != EMBAC_OK)
			goto hardware_failed;
#endif
	}
	NRF_OSCILLATORS->PLL.FREQ = pll_val;
#ifndef EMBAC_HOST_TEST
	while ((NRF_OSCILLATORS->PLL.CURRENTFREQ &
	        OSCILLATORS_PLL_CURRENTFREQ_CURRENTFREQ_Msk) != pll_val) {
		if (embac_nrf_expired(start, config->startup_timeout_ms)) {
			status = EMBAC_ERROR_TIMEOUT;
			goto hardware_failed;
		}
		embac_nrf_poll();
	}
#endif
	if (config->lse_crystal_hz) {
		uint32_t analog_cnf = embac_nrf_pin_cnf(
		    GPIO_PIN_CNF_DIR_Input, GPIO_PIN_CNF_INPUT_Disconnect,
		    GPIO_PIN_CNF_PULL_Disabled, GPIO_PIN_CNF_DRIVE0_S0,
		    GPIO_PIN_CNF_DRIVE1_S1);
		embac_nrf_pin_config(embac_nrf_lfxo_pins[0], analog_cnf);
		embac_nrf_pin_config(embac_nrf_lfxo_pins[1], analog_cnf);
#ifndef EMBAC_HOST_TEST
		uint32_t lfstat = NRF_CLOCK->LFCLK.STAT;
		bool already_lfxo =
		    (lfstat & CLOCK_LFCLK_STAT_STATE_Msk) != 0u &&
		    ((lfstat & CLOCK_LFCLK_STAT_SRC_Msk) >>
		     CLOCK_LFCLK_STAT_SRC_Pos) == CLOCK_LFCLK_STAT_SRC_LFXO;
		if (!already_lfxo) {
			lfclk_stop_sync();
			configure_lfxo_intcap();
			NRF_CLOCK->LFCLK.SRC =
			    (CLOCK_LFCLK_SRC_SRC_LFXO << CLOCK_LFCLK_SRC_SRC_Pos);
			NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
			(void)NRF_CLOCK->EVENTS_LFCLKSTARTED;
			NRF_CLOCK->TASKS_LFCLKSTART = 1u;
			status = embac_nrf_wait_nonzero(&NRF_CLOCK->EVENTS_LFCLKSTARTED,
			                                start, config->startup_timeout_ms);
			if (status != EMBAC_OK)
				goto hardware_failed;
		}
#else
		NRF_CLOCK->LFCLK.SRC =
		    (CLOCK_LFCLK_SRC_SRC_LFXO << CLOCK_LFCLK_SRC_SRC_Pos);
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
		(void)NRF_CLOCK->EVENTS_LFCLKSTARTED;
		NRF_CLOCK->TASKS_LFCLKSTART = 1u;
		status = embac_nrf_wait_nonzero(&NRF_CLOCK->EVENTS_LFCLKSTARTED, start,
		                                config->startup_timeout_ms);
		if (status != EMBAC_OK)
			goto hardware_failed;
#endif
	}

	key = embac_nrf_lock();
	*clocks = (embac_clocks_t){._self = clocks,
	                           ._config = *config,
	                           ._system_hz = target_hz,
	                           ._ahb_hz = target_hz,
	                           ._apb1_hz = 16000000u,
	                           ._apb2_hz = 16000000u};
	embac_nrf_unlock(key);
	return EMBAC_OK;

hardware_failed:
	NRF_OSCILLATORS->PLL.FREQ = old_pll;
	if (config->hse_crystal_hz)
		NRF_CLOCK->TASKS_XOSTOP = 1u;
	if (config->lse_crystal_hz) {
#ifndef EMBAC_HOST_TEST
		lfclk_restore_lfrc();
#else
		NRF_CLOCK->TASKS_LFCLKSTOP = 1u;
		NRF_CLOCK->LFCLK.SRC =
		    (CLOCK_LFCLK_SRC_SRC_LFRC << CLOCK_LFCLK_SRC_SRC_Pos);
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
		NRF_CLOCK->TASKS_LFCLKSTART = 1u;
#endif
	}
	key = embac_nrf_lock();
claim_failed:
	release_pins(config, clocks);
	embac_nrf_active_clocks = NULL;
	embac_nrf_unlock(key);
	return status;
}

embac_status_t embac_clocks_deinit(embac_clocks_t* clocks) {
	if (!embac_nrf_clocks_valid(clocks))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_clock_users) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	NRF_OSCILLATORS->PLL.FREQ =
	    (OSCILLATORS_PLL_FREQ_FREQ_CK64M << OSCILLATORS_PLL_FREQ_FREQ_Pos);
	if (clocks->_config.hse_crystal_hz)
		NRF_CLOCK->TASKS_XOSTOP = 1u;
	if (clocks->_config.lse_crystal_hz) {
#ifndef EMBAC_HOST_TEST
		lfclk_restore_lfrc();
#else
		NRF_CLOCK->TASKS_LFCLKSTOP = 1u;
		NRF_CLOCK->LFCLK.SRC =
		    (CLOCK_LFCLK_SRC_SRC_LFRC << CLOCK_LFCLK_SRC_SRC_Pos);
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 0u;
		(void)NRF_CLOCK->EVENTS_LFCLKSTARTED;
		NRF_CLOCK->TASKS_LFCLKSTART = 1u;
#endif
	}
	release_pins(&clocks->_config, clocks);
	clocks->_self = NULL;
	embac_nrf_active_clocks = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

uint32_t embac_clocks_system_hz(const embac_clocks_t* clocks) {
	return embac_nrf_clocks_valid(clocks) ? clocks->_system_hz : 0u;
}
uint32_t embac_clocks_ahb_hz(const embac_clocks_t* clocks) {
	return embac_nrf_clocks_valid(clocks) ? clocks->_ahb_hz : 0u;
}
uint32_t embac_clocks_apb1_hz(const embac_clocks_t* clocks) {
	return embac_nrf_clocks_valid(clocks) ? clocks->_apb1_hz : 0u;
}
uint32_t embac_clocks_apb2_hz(const embac_clocks_t* clocks) {
	return embac_nrf_clocks_valid(clocks) ? clocks->_apb2_hz : 0u;
}
