#include "embac_nrf54_grtc.h"
#include "internal.h"

void embac_nrf_grtc_init(void) {
	NRF_GRTC->TASKS_STOP = 1u;
	NRF_GRTC->EVENTS_COMPARE[0] = 0u;
	NRF_GRTC->INTENCLR0 = 0xffffffffu;
	NRF_GRTC->CC[0].CCEN = 0u;
	NRF_GRTC->CLKCFG =
	    (GRTC_CLKCFG_CLKSEL_LFLPRC << GRTC_CLKCFG_CLKSEL_Pos) |
	    (1UL << GRTC_CLKCFG_CLKFASTDIV_Pos);
	NRF_GRTC->SYSCOUNTER[0].ACTIVE = GRTC_SYSCOUNTER_ACTIVE_ACTIVE_Msk;
	NRF_GRTC->MODE =
	    (GRTC_MODE_SYSCOUNTEREN_Enabled << GRTC_MODE_SYSCOUNTEREN_Pos) |
	    (GRTC_MODE_AUTOEN_CpuActive << GRTC_MODE_AUTOEN_Pos);
	NRF_GRTC->TASKS_START = 1u;
	(void)embac_nrf_irq_acquire((uint16_t)GRTC_0_IRQn, 3u);
#ifndef EMBAC_HOST_TEST
	for (uint32_t spin = 0u; spin < 100000u; ++spin) {
		uint32_t hi = NRF_GRTC->SYSCOUNTER[0].SYSCOUNTERH;
		if ((hi & GRTC_SYSCOUNTER_SYSCOUNTERH_LOADED_Msk) != 0u &&
		    (hi & GRTC_SYSCOUNTER_SYSCOUNTERH_BUSY_Msk) == 0u)
			break;
	}
#endif
}

uint64_t embac_nrf_grtc_now_us(void) {
#ifdef EMBAC_HOST_TEST
	uint32_t lo = NRF_GRTC->SYSCOUNTER[0].SYSCOUNTERL;
	uint32_t hi = NRF_GRTC->SYSCOUNTER[0].SYSCOUNTERH &
	              GRTC_SYSCOUNTER_SYSCOUNTERH_VALUE_Msk;
	return ((uint64_t)hi << 32u) | (uint64_t)lo;
#else
	uint32_t lo, hi;
	for (uint32_t guard = 0u; guard < 10000u; ++guard) {
		lo = NRF_GRTC->SYSCOUNTER[0].SYSCOUNTERL;
		hi = NRF_GRTC->SYSCOUNTER[0].SYSCOUNTERH;
		if ((hi & (GRTC_SYSCOUNTER_SYSCOUNTERH_BUSY_Msk |
		           GRTC_SYSCOUNTER_SYSCOUNTERH_OVERFLOW_Msk)) == 0u)
			break;
	}
	return ((uint64_t)(hi & GRTC_SYSCOUNTER_SYSCOUNTERH_VALUE_Msk) << 32u) |
	       (uint64_t)lo;
#endif
}

uint32_t embac_nrf_grtc_now_ms(void* user) {
	(void)user;
	return (uint32_t)(embac_nrf_grtc_now_us() / 1000u);
}

static void arm_compare0_us(uint32_t us) {
	uint64_t now = embac_nrf_grtc_now_us();
	uint64_t target = now + (uint64_t)(us < 50u ? 50u : us);
	NRF_GRTC->CC[0].CCEN = 0u;
	NRF_GRTC->EVENTS_COMPARE[0] = 0u;
	NRF_GRTC->CC[0].CCL = (uint32_t)(target & 0xffffffffu);
	NRF_GRTC->CC[0].CCH = (uint32_t)((target >> 32u) & GRTC_CC_CCH_CCH_Msk);
	NRF_GRTC->CC[0].CCEN =
	    (GRTC_CC_CCEN_ACTIVE_Enable << GRTC_CC_CCEN_ACTIVE_Pos);
	NRF_GRTC->INTENSET0 = GRTC_INTENSET0_COMPARE0_Msk;
}

static void disarm_compare0(void) {
	NRF_GRTC->INTENCLR0 = GRTC_INTENCLR0_COMPARE0_Msk;
	NRF_GRTC->CC[0].CCEN = 0u;
	NRF_GRTC->EVENTS_COMPARE[0] = 0u;
}

void embac_nrf_grtc_wfi_ms(uint32_t max_ms) {
	if (max_ms == 0u)
		return;
	uint64_t us64 = (uint64_t)max_ms * 1000u;
	uint32_t us = us64 > UINT32_MAX ? UINT32_MAX : (uint32_t)us64;
	arm_compare0_us(us);
#ifndef EMBAC_HOST_TEST
	if ((NRF_GRTC->CC[0].CCEN & GRTC_CC_CCEN_PASTCC_Msk) == 0u &&
	    NRF_GRTC->EVENTS_COMPARE[0] == 0u) {
		__DSB();
		__WFI();
	}
#endif
	disarm_compare0();
}

void embac_nrf_grtc_sleep_us(uint32_t us) {
	if (us == 0u)
		return;
	uint64_t deadline = embac_nrf_grtc_now_us() + (uint64_t)us;
#ifndef EMBAC_HOST_TEST
	for (;;) {
		uint64_t now = embac_nrf_grtc_now_us();
		if (now >= deadline)
			break;
		uint64_t rem = deadline - now;
		if (rem >= 100u) {
			uint32_t step = rem > UINT32_MAX ? UINT32_MAX : (uint32_t)rem;
			arm_compare0_us(step);
			if ((NRF_GRTC->CC[0].CCEN & GRTC_CC_CCEN_PASTCC_Msk) == 0u &&
			    NRF_GRTC->EVENTS_COMPARE[0] == 0u) {
				__DSB();
				__WFI();
			}
			disarm_compare0();
		}
	}
#else
	(void)deadline;
	embac_nrf_test_poll();
#endif
}

#if defined(EMBAC_DEFAULT_IRQ_HANDLERS) && !defined(EMBAC_HOST_TEST)
void GRTC_0_IRQHandler(void) {
	if (NRF_GRTC->EVENTS_COMPARE[0]) {
		NRF_GRTC->EVENTS_COMPARE[0] = 0u;
		NRF_GRTC->INTENCLR0 = GRTC_INTENCLR0_COMPARE0_Msk;
		NRF_GRTC->CC[0].CCEN = 0u;
	}
}
#endif
