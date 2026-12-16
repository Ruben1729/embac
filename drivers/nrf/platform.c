#include "internal.h"

embac_uart_t* embac_nrf_uart_owners[EMBAC_NRF_UART_COUNT];
embac_i2c_t* embac_nrf_i2c_owners[EMBAC_NRF_I2C_COUNT];
embac_spi_controller_t* embac_nrf_spi_owners[EMBAC_NRF_SPI_COUNT];
embac_pwm_t* embac_nrf_pwm_owners[EMBAC_NRF_PWM_COUNT];
embac_adc_t* embac_nrf_adc_owner;
embac_wdt_t* embac_nrf_wdt_owner;
embac_flash_t* embac_nrf_flash_owner;
const void* embac_nrf_slot_owners[EMBAC_NRF_SLOT_COUNT];
embac_exti_input_t* embac_nrf_exti_owners[EMBAC_NRF_GPIOTE_CHANNELS];
embac_clocks_t* embac_nrf_active_clocks;
uint32_t embac_nrf_clock_users;

static const void* pin_owners[EMBAC_NRF_PORT_COUNT * 32u];
static uint8_t irq_users[EMBAC_NRF_IRQ_MAX], irq_priorities[EMBAC_NRF_IRQ_MAX];
static embac_now_ms_fn now_source;
static void* now_user;

const char* embac_status_string(embac_status_t status) {
	static const char* const names[] = {"ok",
	                                    "invalid configuration",
	                                    "unsupported",
	                                    "resource busy",
	                                    "timeout",
	                                    "cancelled",
	                                    "I/O error",
	                                    "NACK",
	                                    "arbitration lost",
	                                    "overflow",
	                                    "protocol error",
	                                    "not initialized"};
	return (unsigned)status < sizeof(names) / sizeof(names[0]) ? names[status]
	                                                           : "unknown";
}

uint32_t embac_nrf_lock(void) {
#ifdef EMBAC_HOST_TEST
	return 0u;
#else
	uint32_t previous = __get_PRIMASK();
	__disable_irq();
	__DMB();
	return previous;
#endif
}

void embac_nrf_unlock(uint32_t previous) {
#ifdef EMBAC_HOST_TEST
	(void)previous;
#else
	__DMB();
	__set_PRIMASK(previous);
#endif
}

embac_status_t embac_time_set_source(embac_now_ms_fn source, void* user) {
	if (source == NULL)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (embac_nrf_active_clocks != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	now_source = source;
	now_user = user;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

bool embac_nrf_time_ready(void) { return now_source != NULL; }

uint32_t embac_time_now_ms(void) {
	return now_source != NULL ? now_source(now_user) : 0u;
}

embac_status_t embac_nrf_timeout_valid(uint32_t ms) {
	if (!embac_nrf_time_ready())
		return EMBAC_ERROR_NOT_INITIALIZED;
	return ms <= INT32_MAX ? EMBAC_OK : EMBAC_ERROR_INVALID_CONFIGURATION;
}

bool embac_nrf_expired(uint32_t start, uint32_t ms) {
	return (uint32_t)(embac_time_now_ms() - start) >= ms;
}

void embac_nrf_poll(void) {
#ifdef EMBAC_HOST_TEST
	embac_nrf_test_poll();
#else
	__NOP();
#endif
}

embac_status_t embac_nrf_wait_nonzero(volatile uint32_t* reg, uint32_t start,
                                      uint32_t timeout_ms) {
	while (*reg == 0u) {
		if (embac_nrf_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_nrf_poll();
	}
	return EMBAC_OK;
}

bool embac_nrf_clocks_valid(const embac_clocks_t* clocks) {
	return clocks != NULL && clocks == embac_nrf_active_clocks &&
	       clocks->_self == clocks;
}

embac_status_t embac_nrf_clock_acquire(const embac_clocks_t* clocks) {
	if (!embac_nrf_clocks_valid(clocks))
		return EMBAC_ERROR_NOT_INITIALIZED;
	++embac_nrf_clock_users;
	return EMBAC_OK;
}

void embac_nrf_clock_release(const embac_clocks_t* clocks) {
	if (embac_nrf_clocks_valid(clocks) && embac_nrf_clock_users != 0u)
		--embac_nrf_clock_users;
}

static unsigned pin_slot(embac_pin_t pin) {
	return (EMBAC_PIN_PORT(pin) << 5u) | EMBAC_PIN_INDEX(pin);
}

bool embac_device_pin_available(embac_pin_t pin) {
	unsigned port = EMBAC_PIN_PORT(pin), index = EMBAC_PIN_INDEX(pin);
	return port < EMBAC_NRF_PORT_COUNT && index < 32u &&
	       (embac_nrf_ports[port].mask & (1u << index)) != 0u;
}

bool embac_nrf_pin_owned(embac_pin_t pin, const void* owner) {
	return embac_device_pin_available(pin) &&
	       pin_owners[pin_slot(pin)] == owner;
}

embac_status_t embac_nrf_pin_claim(embac_pin_t pin, const void* owner,
                                   bool allow_reserved) {
	if (!embac_device_pin_available(pin) || owner == NULL)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	unsigned port = EMBAC_PIN_PORT(pin), index = EMBAC_PIN_INDEX(pin);
	if (!allow_reserved && (embac_nrf_ports[port].reserved & (1u << index)))
		return EMBAC_ERROR_UNSUPPORTED;
	unsigned slot = pin_slot(pin);
	if (pin_owners[slot] != NULL)
		return EMBAC_ERROR_RESOURCE_BUSY;
	pin_owners[slot] = owner;
	return EMBAC_OK;
}

void embac_nrf_pin_config(embac_pin_t pin, uint32_t cnf) {
	embac_nrf_ports[EMBAC_PIN_PORT(pin)].regs->PIN_CNF[EMBAC_PIN_INDEX(pin)] =
	    cnf;
}

void embac_nrf_pin_release(embac_pin_t pin, const void* owner) {
	if (embac_device_pin_available(pin) && pin_owners[pin_slot(pin)] == owner) {
		embac_nrf_pin_config(
		    pin, embac_nrf_pin_cnf(GPIO_PIN_CNF_DIR_Input,
		                           GPIO_PIN_CNF_INPUT_Disconnect,
		                           GPIO_PIN_CNF_PULL_Disabled,
		                           GPIO_PIN_CNF_DRIVE0_S0,
		                           GPIO_PIN_CNF_DRIVE1_S1));
		pin_owners[pin_slot(pin)] = NULL;
	}
}

void embac_nrf_pin_write(embac_pin_t pin, bool high) {
	NRF_GPIO_Type* port = embac_nrf_ports[EMBAC_PIN_PORT(pin)].regs;
	uint32_t bit = 1u << EMBAC_PIN_INDEX(pin);
	if (high) {
		port->OUTSET = bit;
#ifdef EMBAC_HOST_TEST
		port->OUT |= bit;
#endif
	} else {
		port->OUTCLR = bit;
#ifdef EMBAC_HOST_TEST
		port->OUT &= ~bit;
#endif
	}
}

bool embac_nrf_pin_read(embac_pin_t pin) {
	return (embac_nrf_ports[EMBAC_PIN_PORT(pin)].regs->IN &
	        (1u << EMBAC_PIN_INDEX(pin))) != 0u;
}

uint32_t embac_nrf_pin_psel(embac_pin_t pin) {
	return ((uint32_t)EMBAC_PIN_PORT(pin) << 5u) |
	       (uint32_t)EMBAC_PIN_INDEX(pin);
}

embac_status_t embac_nrf_slot_claim(uint8_t slot, const void* owner) {
	if (slot >= EMBAC_NRF_SLOT_COUNT || owner == NULL)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (embac_nrf_slot_owners[slot] != NULL)
		return EMBAC_ERROR_RESOURCE_BUSY;
	embac_nrf_slot_owners[slot] = owner;
	return EMBAC_OK;
}

void embac_nrf_slot_release(uint8_t slot, const void* owner) {
	if (slot < EMBAC_NRF_SLOT_COUNT && embac_nrf_slot_owners[slot] == owner)
		embac_nrf_slot_owners[slot] = NULL;
}

bool embac_nrf_owner_used(const void* owner) {
	if (owner == NULL)
		return true;
	if (embac_nrf_active_clocks == owner || embac_nrf_adc_owner == owner ||
	    embac_nrf_wdt_owner == owner || embac_nrf_flash_owner == owner)
		return true;
	for (unsigned i = 0; i < EMBAC_NRF_PORT_COUNT * 32u; ++i)
		if (pin_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_SLOT_COUNT; ++i)
		if (embac_nrf_slot_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_UART_COUNT; ++i)
		if (embac_nrf_uart_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_I2C_COUNT; ++i)
		if (embac_nrf_i2c_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_SPI_COUNT; ++i)
		if (embac_nrf_spi_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_PWM_COUNT; ++i)
		if (embac_nrf_pwm_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < EMBAC_NRF_GPIOTE_CHANNELS; ++i)
		if (embac_nrf_exti_owners[i] == owner)
			return true;
	return false;
}

embac_status_t embac_nrf_irq_acquire(uint16_t irq, uint8_t priority) {
#ifdef EMBAC_DEFAULT_IRQ_HANDLERS
	extern void embac_nrf_vectors_link(void);
	embac_nrf_vectors_link();
#endif
	if (irq >= EMBAC_NRF_IRQ_MAX || priority >= 8u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (irq_users[irq] && irq_priorities[irq] != priority)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (irq_users[irq] == UINT8_MAX)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (irq_users[irq]++ == 0u) {
		irq_priorities[irq] = priority;
#ifdef EMBAC_HOST_TEST
		embac_nrf_test_irq_enabled[irq] = true;
#else
		/* Direct NVIC ISER/ICPR/IPR writes (Cortex-M33 standard NVIC). */
		volatile uint32_t* nvic_icpr =
		    (volatile uint32_t*)0xE000E280UL + (irq >> 5u);
		volatile uint32_t* nvic_iser =
		    (volatile uint32_t*)0xE000E100UL + (irq >> 5u);
		volatile uint8_t* nvic_ipr = (volatile uint8_t*)0xE000E400UL + irq;
		*nvic_icpr = 1u << (irq & 31u);
		*nvic_ipr = (uint8_t)(priority << 5u);
		*nvic_iser = 1u << (irq & 31u);
#endif
	}
	return EMBAC_OK;
}

void embac_nrf_irq_release(uint16_t irq) {
	if (irq < EMBAC_NRF_IRQ_MAX && irq_users[irq] && --irq_users[irq] == 0u) {
#ifdef EMBAC_HOST_TEST
		embac_nrf_test_irq_enabled[irq] = false;
#else
		volatile uint32_t* nvic_icer =
		    (volatile uint32_t*)0xE000E180UL + (irq >> 5u);
		volatile uint32_t* nvic_icpr =
		    (volatile uint32_t*)0xE000E280UL + (irq >> 5u);
		*nvic_icer = 1u << (irq & 31u);
		*nvic_icpr = 1u << (irq & 31u);
#endif
	}
}

void embac_nrf_dispatch_irq(uint16_t irq) {
	for (unsigned i = 0; i < EMBAC_NRF_UART_COUNT; ++i)
		if (embac_nrf_uart_owners[i] && embac_nrf_uarts[i]->irq == irq)
			embac_uart_on_irq(embac_nrf_uart_owners[i]);
	for (unsigned i = 0; i < EMBAC_NRF_I2C_COUNT; ++i)
		if (embac_nrf_i2c_owners[i] && embac_nrf_i2cs[i]->irq == irq)
			embac_i2c_target_on_irq(embac_nrf_i2c_owners[i]);
	if (irq == (uint16_t)GPIOTE20_0_IRQn || irq == (uint16_t)GPIOTE20_1_IRQn)
		embac_exti_on_irq();
}

void embac_device_on_irq(uint32_t irqn) {
	if (irqn < EMBAC_NRF_IRQ_MAX)
		embac_nrf_dispatch_irq((uint16_t)irqn);
}
