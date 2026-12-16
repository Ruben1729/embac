#include "internal.h"

static bool valid(const embac_exti_input_t* driver) {
	return driver && driver->_self == driver &&
	       driver->_channel < EMBAC_NRF_GPIOTE_CHANNELS &&
	       embac_nrf_pin_owned(driver->_pin, driver) &&
	       embac_nrf_exti_owners[driver->_channel] == driver;
}

static uint32_t pull_bits(embac_gpio_pull_t pull) {
	if (pull == EMBAC_GPIO_PULL_UP)
		return GPIO_PIN_CNF_PULL_Pullup;
	if (pull == EMBAC_GPIO_PULL_DOWN)
		return GPIO_PIN_CNF_PULL_Pulldown;
	return GPIO_PIN_CNF_PULL_Disabled;
}

embac_status_t embac_exti_input_build(const embac_exti_input_config_t* config,
                                      embac_exti_input_t* driver) {
	if (!config || !driver || !embac_device_pin_available(config->pin) ||
	    !(0xAu & (1u << EMBAC_PIN_PORT(config->pin))) ||
	    (unsigned)config->pull > 2u || (unsigned)config->edge < 1u ||
	    (unsigned)config->edge > 3u || config->interrupt_priority >= 8u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver)) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	uint8_t channel = EMBAC_NRF_GPIOTE_CHANNELS;
	for (uint8_t i = 0; i < EMBAC_NRF_GPIOTE_CHANNELS; ++i) {
		if (embac_nrf_exti_owners[i] == NULL) {
			channel = i;
			break;
		}
	}
	if (channel >= EMBAC_NRF_GPIOTE_CHANNELS) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_nrf_clock_acquire(embac_nrf_active_clocks);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_pin_claim(config->pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_clock;
	status = embac_nrf_irq_acquire((uint16_t)EMBAC_NRF_GPIOTE20_IRQn,
	                               config->interrupt_priority);
	if (status != EMBAC_OK)
		goto fail_pin;

	embac_nrf_pin_config(config->pin,
	                     embac_nrf_pin_cnf(GPIO_PIN_CNF_DIR_Input,
	                                       GPIO_PIN_CNF_INPUT_Connect,
	                                       pull_bits(config->pull),
	                                       GPIO_PIN_CNF_DRIVE0_S0,
	                                       GPIO_PIN_CNF_DRIVE1_S1));
	uint32_t pol_enum = config->edge == EMBAC_EXTI_RISING_EDGE
	                        ? GPIOTE_CONFIG_POLARITY_LoToHi
	                    : config->edge == EMBAC_EXTI_FALLING_EDGE
	                        ? GPIOTE_CONFIG_POLARITY_HiToLo
	                        : GPIOTE_CONFIG_POLARITY_Toggle;
	uint32_t pin_idx = EMBAC_PIN_INDEX(config->pin);
	uint32_t port_idx = EMBAC_PIN_PORT(config->pin);
	NRF_GPIOTE20->EVENTS_IN[channel] = 0u;
	NRF_GPIOTE20->CONFIG[channel] =
	    (GPIOTE_CONFIG_MODE_Event << GPIOTE_CONFIG_MODE_Pos) |
	    ((pin_idx << GPIOTE_CONFIG_PSEL_Pos) & GPIOTE_CONFIG_PSEL_Msk) |
	    ((port_idx << GPIOTE_CONFIG_PORT_Pos) & GPIOTE_CONFIG_PORT_Msk) |
	    (pol_enum << GPIOTE_CONFIG_POLARITY_Pos);
#ifdef NRF_TRUSTZONE_NONSECURE
	NRF_GPIOTE20->INTENSET0 = 1u << channel;
#else
	NRF_GPIOTE20->INTENSET1 = 1u << channel;
#endif

	*driver = (embac_exti_input_t){._self = driver,
	                               ._clocks = embac_nrf_active_clocks,
	                               ._pin = config->pin,
	                               ._edge = (uint8_t)config->edge,
	                               ._channel = channel};
	embac_nrf_exti_owners[channel] = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;

fail_pin:
	embac_nrf_pin_release(config->pin, driver);
fail_clock:
	embac_nrf_clock_release(embac_nrf_active_clocks);
	embac_nrf_unlock(key);
	return status;
}

embac_status_t embac_exti_input_read(const embac_exti_input_t* driver,
                                     embac_gpio_level_t* level) {
	if (!level)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	*level = embac_nrf_pin_read(driver->_pin) ? EMBAC_GPIO_HIGH
	                                          : EMBAC_GPIO_LOW;
	return EMBAC_OK;
}

embac_status_t embac_exti_input_wait_for_level(embac_exti_input_t* driver,
                                               embac_gpio_level_t level,
                                               uint32_t timeout_ms) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if ((unsigned)level > 1u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	if (!((level == EMBAC_GPIO_HIGH ? EMBAC_EXTI_RISING_EDGE
	                                : EMBAC_EXTI_FALLING_EDGE) &
	      driver->_edge))
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t start = embac_time_now_ms();
	for (;;) {
		if (embac_nrf_pin_read(driver->_pin) == (level == EMBAC_GPIO_HIGH))
			return EMBAC_OK;
		if (embac_nrf_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_nrf_poll();
	}
}

void embac_exti_on_irq(void) {
	uint32_t key = embac_nrf_lock();
	for (unsigned ch = 0; ch < EMBAC_NRF_GPIOTE_CHANNELS; ++ch) {
		if (NRF_GPIOTE20->EVENTS_IN[ch] && embac_nrf_exti_owners[ch]) {
			NRF_GPIOTE20->EVENTS_IN[ch] = 0u;
			(void)NRF_GPIOTE20->EVENTS_IN[ch];
			++embac_nrf_exti_owners[ch]->_events;
		}
	}
	embac_nrf_unlock(key);
}

embac_status_t embac_exti_input_deinit(embac_exti_input_t* driver) {
	if (!valid(driver))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	uint8_t ch = driver->_channel;
#ifdef NRF_TRUSTZONE_NONSECURE
	NRF_GPIOTE20->INTENCLR0 = 1u << ch;
#else
	NRF_GPIOTE20->INTENCLR1 = 1u << ch;
#endif
	NRF_GPIOTE20->CONFIG[ch] =
	    (GPIOTE_CONFIG_MODE_Disabled << GPIOTE_CONFIG_MODE_Pos);
	NRF_GPIOTE20->EVENTS_IN[ch] = 0u;
	embac_nrf_exti_owners[ch] = NULL;
	embac_nrf_irq_release((uint16_t)EMBAC_NRF_GPIOTE20_IRQn);
	embac_nrf_pin_release(driver->_pin, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
