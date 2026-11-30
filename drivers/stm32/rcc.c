#include "internal.h"

static bool clock_fault;
static stmini_status_t poison_clock(bool invalidate_handle) {
	uint32_t key = stmini_lock();
	if (invalidate_handle && stmini_active_clocks)
		stmini_active_clocks->_self = NULL;
	stmini_active_clocks = NULL;
	clock_fault = true;
	/* Keep oscillator pins reserved. Hardware clock state is unknown; only
	 * reset can safely make them available again. No new tree may be built. */
	stmini_unlock(key);
	return STMINI_ERROR_IO;
}
static int ahb_encoding(uint16_t divider) {
	static const uint16_t dividers[] = {1, 2, 4, 8, 16, 64, 128, 256, 512};
	for (unsigned i = 0; i < 9u; ++i)
		if (dividers[i] == divider)
			return i == 0u ? 0 : (int)i + 7;
	return -1;
}
static int apb_encoding(uint16_t divider) {
	static const uint16_t dividers[] = {1, 2, 4, 8, 16};
	for (unsigned i = 0; i < 5u; ++i)
		if (dividers[i] == divider)
			return i == 0u ? 0 : (int)i + 3;
	return -1;
}
static void release_pins(const stmini_clocks_config_t* config,
                         const void* owner) {
	if (config->hse_crystal_hz)
		for (unsigned i = 0; i < 2u; ++i)
			stmini_pin_release(stmini_hse_pins[i], owner);
	if (config->lse_crystal_hz) {
		stmini_pin_release(STMINI_PIN_PC14, owner);
		stmini_pin_release(STMINI_PIN_PC15, owner);
	}
}
stmini_status_t stmini_clocks_build(const stmini_clocks_config_t* config,
                                    stmini_clocks_t* clocks) {
	if (clock_fault)
		return STMINI_ERROR_IO;
	if (!config || !clocks || config->instance != STMINI_RCC ||
	    (unsigned)config->system_source > 2u ||
	    (config->lse_crystal_hz && config->lse_crystal_hz != 32768u) ||
	    (config->hse_crystal_hz && (config->hse_crystal_hz < 4000000u ||
	                                config->hse_crystal_hz > 32000000u)) ||
	    (config->system_source != STMINI_CLOCK_SOURCE_HSI16 &&
	     !config->hse_crystal_hz))
		return STMINI_ERROR_INVALID_CONFIGURATION;
#if !defined(STMINI_DEVICE_STM32WB35CE)
	if (config->system_source == STMINI_CLOCK_SOURCE_WB_PLL64)
		return STMINI_ERROR_UNSUPPORTED;
#else
	if (config->system_source == STMINI_CLOCK_SOURCE_WB_PLL64 &&
	    ((RCC->CR & RCC_CR_PLLON) || config->hse_crystal_hz != 32000000u))
		return STMINI_ERROR_UNSUPPORTED;
#endif
#if defined(STMINI_DEVICE_STM32WB35CE)
	if (config->hse_crystal_hz && config->hse_crystal_hz != 32000000u)
		return STMINI_ERROR_UNSUPPORTED;
	if (PWR->CR4 & PWR_CR4_C2BOOT)
		return STMINI_ERROR_RESOURCE_BUSY;
#endif
	int ahb = ahb_encoding(config->ahb_divider),
	    apb1 = apb_encoding(config->apb1_divider),
	    apb2 = apb_encoding(config->apb2_divider);
	if (ahb < 0 || apb1 < 0 || apb2 < 0)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	stmini_status_t status = stmini_timeout_valid(config->startup_timeout_ms);
	if (status != STMINI_OK)
		return status;
	/* Startup-only tree: accept reset MSI/HSI, never silently dismantle a PLL.
	 */
	uint32_t old_cfgr = RCC->CFGR, old_cr = RCC->CR, old_bdcr = RCC->BDCR;
	if (((old_cfgr & RCC_CFGR_SWS) >> RCC_CFGR_SWS_Pos) > 1u)
		return STMINI_ERROR_UNSUPPORTED;
#if defined(STMINI_DEVICE_STM32G473CC)
	if ((old_cfgr & RCC_CFGR_SWS) != (1u << RCC_CFGR_SWS_Pos))
		return STMINI_ERROR_UNSUPPORTED;
#endif
#if defined(RCC_CR_HSEBYP)
	if (config->hse_crystal_hz && (old_cr & RCC_CR_HSEBYP))
		return STMINI_ERROR_UNSUPPORTED;
#endif
	if (config->lse_crystal_hz && (old_bdcr & RCC_BDCR_LSEBYP))
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (stmini_active_clocks || stmini_owner_used(clocks)) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	/* Reserve the tree before dropping the critical section for oscillator
	 * waits. */
	stmini_active_clocks = clocks;
	if (config->hse_crystal_hz)
		for (unsigned i = 0; i < 2u; ++i) {
			if (stmini_hse_pins[i] == STMINI_PIN_NONE)
				continue;
			status = stmini_pin_claim(stmini_hse_pins[i], clocks, false);
			if (status != STMINI_OK)
				goto claim_failed;
		}
	if (config->lse_crystal_hz) {
		status = stmini_pin_claim(STMINI_PIN_PC14, clocks, false);
		if (status != STMINI_OK)
			goto claim_failed;
		status = stmini_pin_claim(STMINI_PIN_PC15, clocks, false);
		if (status != STMINI_OK)
			goto claim_failed;
	}
	if (config->hse_crystal_hz)
		for (unsigned i = 0; i < 2u; ++i) {
			if (stmini_hse_pins[i] != STMINI_PIN_NONE)
				stmini_pin_mode(stmini_hse_pins[i], 3u, false,
				                STMINI_GPIO_PULL_NONE, STMINI_GPIO_SPEED_LOW,
				                0u);
		}
	if (config->lse_crystal_hz) {
		stmini_pin_mode(STMINI_PIN_PC14, 3u, false, STMINI_GPIO_PULL_NONE,
		                STMINI_GPIO_SPEED_LOW, 0u);
		stmini_pin_mode(STMINI_PIN_PC15, 3u, false, STMINI_GPIO_PULL_NONE,
		                STMINI_GPIO_SPEED_LOW, 0u);
	}
	stmini_unlock(key);
	uint32_t start = stmini_time_now_ms();
#if defined(STMINI_DEVICE_STM32G473CC)
	RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
	(void)RCC->APB1ENR1;
#endif
	/* Set voltage and flash latency before increasing the clock. */
	PWR->CR1 = (PWR->CR1 & ~PWR_CR1_VOS) | PWR_CR1_VOS_0;
	status = stmini_wait_bits(&PWR->SR2, PWR_SR2_VOSF, 0u, start,
	                          config->startup_timeout_ms);
	if (status != STMINI_OK)
		goto hardware_failed;
	uint32_t latency = config->system_source == STMINI_CLOCK_SOURCE_WB_PLL64
	                       ? 3u
	                       : 1u;
	if ((FLASH->ACR & FLASH_ACR_LATENCY) < latency) {
		FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | latency;
		status = stmini_wait_bits(&FLASH->ACR, FLASH_ACR_LATENCY, latency,
		                          start, config->startup_timeout_ms);
		if (status != STMINI_OK)
			goto hardware_failed;
	}
	RCC->CR |= RCC_CR_HSION;
	status = stmini_wait_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY, start,
	                          config->startup_timeout_ms);
	if (status != STMINI_OK)
		goto hardware_failed;
	if (config->hse_crystal_hz) {
		RCC->CR |= RCC_CR_HSEON;
		status = stmini_wait_bits(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY, start,
		                          config->startup_timeout_ms);
		if (status != STMINI_OK)
			goto hardware_failed;
	}
	if (config->lse_crystal_hz) {
		PWR->CR1 |= PWR_CR1_DBP;
		status = stmini_wait_bits(&PWR->CR1, PWR_CR1_DBP, PWR_CR1_DBP, start,
		                          config->startup_timeout_ms);
		if (status != STMINI_OK)
			goto hardware_failed;
		RCC->BDCR |= RCC_BDCR_LSEON;
		status = stmini_wait_bits(&RCC->BDCR, RCC_BDCR_LSERDY, RCC_BDCR_LSERDY,
		                          start, config->startup_timeout_ms);
		if (status != STMINI_OK)
			goto hardware_failed;
	}
	uint32_t source = config->system_source == STMINI_CLOCK_SOURCE_HSI16 ? 1u
	                                                                     : 2u;
#if defined(STMINI_DEVICE_STM32WB35CE)
	if (config->system_source == STMINI_CLOCK_SOURCE_WB_PLL64) {
		RCC->PLLCFGR = 3u | RCC_PLLCFGR_PLLM_0 | (8u << RCC_PLLCFGR_PLLN_Pos) |
		               RCC_PLLCFGR_PLLREN | RCC_PLLCFGR_PLLR_0;
		RCC->CR |= RCC_CR_PLLON;
		status = stmini_wait_bits(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY, start,
		                          config->startup_timeout_ms);
		if (status != STMINI_OK)
			goto hardware_failed;
		/* CPU2 is limited to 32 MHz; configure it before it is booted. */
		RCC->EXTCFGR = (RCC->EXTCFGR & ~RCC_EXTCFGR_C2HPRE) |
		               (8u << RCC_EXTCFGR_C2HPRE_Pos);
		source = 3u;
	}
#endif
	RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
	                           RCC_CFGR_PPRE2)) |
	            source | ((uint32_t)ahb << RCC_CFGR_HPRE_Pos) |
	            ((uint32_t)apb1 << RCC_CFGR_PPRE1_Pos) |
	            ((uint32_t)apb2 << RCC_CFGR_PPRE2_Pos);
	status = stmini_wait_bits(&RCC->CFGR, RCC_CFGR_SWS,
	                          source << RCC_CFGR_SWS_Pos, start,
	                          config->startup_timeout_ms);
	if (status != STMINI_OK)
		goto hardware_failed;
	key = stmini_lock();
	*clocks = (stmini_clocks_t){._self = clocks,
	                            ._config = *config,
	                            ._system_hz = source == 3u ? 64000000u
	                                          : source == 1u
	                                              ? 16000000u
	                                              : config->hse_crystal_hz};
	clocks->_ahb_hz = clocks->_system_hz / config->ahb_divider;
	clocks->_apb1_hz = clocks->_ahb_hz / config->apb1_divider;
	clocks->_apb2_hz = clocks->_ahb_hz / config->apb2_divider;
	stmini_unlock(key);
	return STMINI_OK;

hardware_failed:
	/* Return to the known prior MSI/HSI source before releasing oscillator
	 * pins. Leave increased voltage/flash latency in the safe conservative
	 * state. */
	RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
	                           RCC_CFGR_PPRE2)) |
	            (old_cfgr & (RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
	                         RCC_CFGR_PPRE2));
	if (stmini_wait_bits(&RCC->CFGR, RCC_CFGR_SWS, old_cfgr & RCC_CFGR_SWS,
	                     stmini_time_now_ms(),
	                     config->startup_timeout_ms) != STMINI_OK)
		return poison_clock(false);
	/* Neither previous allowed system source depends on HSE or LSE. */
#if defined(STMINI_DEVICE_STM32WB35CE)
	if (config->system_source == STMINI_CLOCK_SOURCE_WB_PLL64) {
		RCC->CR &= ~RCC_CR_PLLON;
		if (stmini_wait_bits(&RCC->CR, RCC_CR_PLLRDY, 0u, stmini_time_now_ms(),
		                     config->startup_timeout_ms) != STMINI_OK)
			return poison_clock(false);
		RCC->EXTCFGR &= ~RCC_EXTCFGR_C2HPRE;
	}
#endif
	if (!(old_cr & RCC_CR_HSEON))
		RCC->CR &= ~RCC_CR_HSEON;
	if (!(old_bdcr & RCC_BDCR_LSEON))
		RCC->BDCR &= ~RCC_BDCR_LSEON;
	key = stmini_lock();
claim_failed:
	release_pins(config, clocks);
	stmini_active_clocks = NULL;
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_clocks_deinit(stmini_clocks_t* clocks) {
	if (!stmini_clocks_valid(clocks))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (stmini_clock_users) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_unlock(key);
	RCC->CR |= RCC_CR_HSION;
	uint32_t start = stmini_time_now_ms();
	stmini_status_t status = stmini_wait_bits(
	    &RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY, start,
	    clocks->_config.startup_timeout_ms);
	if (status != STMINI_OK)
		return status;
	RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
	                           RCC_CFGR_PPRE2)) |
	            1u;
	status = stmini_wait_bits(&RCC->CFGR, RCC_CFGR_SWS, 1u << RCC_CFGR_SWS_Pos,
	                          start, clocks->_config.startup_timeout_ms);
	if (status != STMINI_OK)
		return poison_clock(true);
#if defined(STMINI_DEVICE_STM32WB35CE)
	if (clocks->_config.system_source == STMINI_CLOCK_SOURCE_WB_PLL64) {
		RCC->CR &= ~RCC_CR_PLLON;
		status = stmini_wait_bits(&RCC->CR, RCC_CR_PLLRDY, 0u,
		                          stmini_time_now_ms(),
		                          clocks->_config.startup_timeout_ms);
		if (status != STMINI_OK)
			return poison_clock(true);
		RCC->EXTCFGR &= ~RCC_EXTCFGR_C2HPRE;
	}
#endif
	key = stmini_lock();
	if (clocks->_config.hse_crystal_hz)
		RCC->CR &= ~RCC_CR_HSEON;
	if (clocks->_config.lse_crystal_hz)
		RCC->BDCR &= ~RCC_BDCR_LSEON;
	release_pins(&clocks->_config, clocks);
	clocks->_self = NULL;
	stmini_active_clocks = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
uint32_t stmini_clocks_system_hz(const stmini_clocks_t* clocks) {
	return stmini_clocks_valid(clocks) ? clocks->_system_hz : 0u;
}
uint32_t stmini_clocks_ahb_hz(const stmini_clocks_t* clocks) {
	return stmini_clocks_valid(clocks) ? clocks->_ahb_hz : 0u;
}
uint32_t stmini_clocks_apb1_hz(const stmini_clocks_t* clocks) {
	return stmini_clocks_valid(clocks) ? clocks->_apb1_hz : 0u;
}
uint32_t stmini_clocks_apb2_hz(const stmini_clocks_t* clocks) {
	return stmini_clocks_valid(clocks) ? clocks->_apb2_hz : 0u;
}
