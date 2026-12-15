#include "internal.h"

embac_uart_t* embac_uart_owners[2];
embac_i2c_t* embac_i2c_owners[3];
embac_dma_channel_t* embac_dma_owners[16];
embac_dac_channel_t* embac_dac_owners[2];
embac_comparator_t* embac_comp_owners[2];
embac_exti_input_t* embac_exti_owners[16];
embac_clocks_t* embac_active_clocks;
uint32_t embac_clock_users;
static const void* pin_owners[128];
static uint8_t irq_users[128], irq_priorities[128];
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
uint32_t embac_lock(void) {
#ifdef EMBAC_HOST_TEST
	return 0u;
#else
	uint32_t previous = __get_PRIMASK();
	__disable_irq();
	__DMB();
	return previous;
#endif
}
void embac_unlock(uint32_t previous) {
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
	uint32_t key = embac_lock();
	if (embac_active_clocks != NULL) {
		embac_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	now_source = source;
	now_user = user;
	embac_unlock(key);
	return EMBAC_OK;
}
bool embac_time_ready(void) { return now_source != NULL; }
uint32_t embac_time_now_ms(void) {
	return now_source != NULL ? now_source(now_user) : 0u;
}
embac_status_t embac_timeout_valid(uint32_t ms) {
	if (!embac_time_ready())
		return EMBAC_ERROR_NOT_INITIALIZED;
	return ms <= INT32_MAX ? EMBAC_OK : EMBAC_ERROR_INVALID_CONFIGURATION;
}
bool embac_expired(uint32_t start, uint32_t ms) {
	return (uint32_t)(embac_time_now_ms() - start) >= ms;
}
void embac_poll(void) {
#ifdef EMBAC_HOST_TEST
	embac_test_poll();
#else
	__NOP();
#endif
}
embac_status_t embac_wait_bits(volatile uint32_t* reg, uint32_t mask,
                                 uint32_t value, uint32_t start,
                                 uint32_t timeout_ms) {
	while ((*reg & mask) != value) {
		if (embac_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_poll();
	}
	return EMBAC_OK;
}
void embac_clear_flags(volatile uint32_t* clear, volatile uint32_t* status,
                        uint32_t mask) {
#ifdef EMBAC_HOST_TEST
	uint32_t before = *status;
	*clear = mask;
	*status = before & ~mask;
#else
	(void)status;
	*clear = mask;
#endif
}
bool embac_clocks_valid(const embac_clocks_t* clocks) {
	return clocks != NULL && clocks == embac_active_clocks &&
	       clocks->_self == clocks;
}
embac_status_t embac_clock_acquire(const embac_clocks_t* clocks) {
	if (!embac_clocks_valid(clocks))
		return EMBAC_ERROR_NOT_INITIALIZED;
	++embac_clock_users;
	return EMBAC_OK;
}
void embac_clock_release(const embac_clocks_t* clocks) {
	if (embac_clocks_valid(clocks) && embac_clock_users != 0u)
		--embac_clock_users;
}
static unsigned pin_slot(embac_pin_t pin) {
	return (EMBAC_PIN_PORT(pin) << 4u) | EMBAC_PIN_INDEX(pin);
}
bool embac_device_pin_available(embac_pin_t pin) {
	unsigned port = EMBAC_PIN_PORT(pin), index = EMBAC_PIN_INDEX(pin);
	return port < 8u && index < 16u &&
	       (embac_ports[port].mask & (1u << index)) != 0u;
}
bool embac_pin_owned(embac_pin_t pin, const void* owner) {
	return embac_device_pin_available(pin) && pin_owners[pin_slot(pin)] == owner;
}
embac_status_t embac_pin_claim(embac_pin_t pin, const void* owner,
                               bool allow_reserved) {
	if (!embac_device_pin_available(pin) || owner == NULL)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	unsigned port = EMBAC_PIN_PORT(pin), index = EMBAC_PIN_INDEX(pin);
	if (!allow_reserved && (embac_ports[port].reserved & (1u << index)))
		return EMBAC_ERROR_UNSUPPORTED;
	unsigned slot = pin_slot(pin);
	if (pin_owners[slot] != NULL)
		return EMBAC_ERROR_RESOURCE_BUSY;
	pin_owners[slot] = owner;
	RCC->AHB2ENR |= 1u << port;
	(void)RCC->AHB2ENR;
	return EMBAC_OK;
}
void embac_pin_mode(embac_pin_t pin, uint8_t mode, bool open_drain,
                    embac_gpio_pull_t pull, embac_gpio_speed_t speed,
                    uint8_t af) {
	GPIO_TypeDef* port = embac_ports[EMBAC_PIN_PORT(pin)].regs;
	unsigned index = EMBAC_PIN_INDEX(pin), shift = index * 2u;
	port->OTYPER = (port->OTYPER & ~(1u << index)) |
	               ((uint32_t)open_drain << index);
	port->PUPDR = (port->PUPDR & ~(3u << shift)) | ((uint32_t)pull << shift);
	port->OSPEEDR = (port->OSPEEDR & ~(3u << shift)) |
	                ((uint32_t)speed << shift);
	unsigned afshift = (index & 7u) * 4u;
	port->AFR[index >> 3u] = (port->AFR[index >> 3u] & ~(15u << afshift)) |
	                         ((uint32_t)af << afshift);
	port->MODER = (port->MODER & ~(3u << shift)) | ((uint32_t)mode << shift);
}
void embac_pin_release(embac_pin_t pin, const void* owner) {
	if (embac_device_pin_available(pin) && pin_owners[pin_slot(pin)] == owner) {
		embac_pin_mode(pin, 3u, false, EMBAC_GPIO_PULL_NONE,
		               EMBAC_GPIO_SPEED_LOW, 0u);
		pin_owners[pin_slot(pin)] = NULL;
		unsigned port = EMBAC_PIN_PORT(pin);
		bool used = false;
		for (unsigned i = port * 16u; i < (port + 1u) * 16u; ++i)
			if (pin_owners[i])
				used = true;
		if (!used)
			RCC->AHB2ENR &= ~(1u << port);
	}
}
void embac_pin_write(embac_pin_t pin, bool high) {
	GPIO_TypeDef* port = embac_ports[EMBAC_PIN_PORT(pin)].regs;
	uint32_t bit = 1u << EMBAC_PIN_INDEX(pin);
	port->BSRR = high ? bit : bit << 16u;
#ifdef EMBAC_HOST_TEST
	port->ODR = high ? port->ODR | bit : port->ODR & ~bit;
#endif
}
bool embac_pin_read(embac_pin_t pin) {
	return (embac_ports[EMBAC_PIN_PORT(pin)].regs->IDR &
	        (1u << EMBAC_PIN_INDEX(pin))) != 0u;
}
bool embac_owner_used(const void* owner) {
	if (owner == NULL)
		return true;
	if (embac_active_clocks == owner)
		return true;
	for (unsigned i = 0; i < 128u; ++i)
		if (pin_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 16u; ++i)
		if (embac_dma_owners[i] == owner || embac_exti_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 3u; ++i)
		if (embac_i2c_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 2u; ++i)
		if (embac_uart_owners[i] == owner || embac_dac_owners[i] == owner ||
		    embac_comp_owners[i] == owner)
			return true;
	return false;
}
const embac_route_t* embac_find_route(const embac_route_t* routes,
                                        size_t count, embac_pin_t pin,
                                        uint8_t signal) {
	for (size_t i = 0; i < count; ++i)
		if (routes[i].pin == pin && routes[i].signal == signal)
			return &routes[i];
	return NULL;
}
embac_status_t embac_irq_acquire(uint8_t irq, uint8_t priority) {
#ifdef EMBAC_DEFAULT_IRQ_HANDLERS
	extern void embac_vectors_link(void);
	embac_vectors_link();
#endif
	if (irq >= 128u || priority >= 16u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (irq_users[irq] && irq_priorities[irq] != priority)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (irq_users[irq] == UINT8_MAX)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (irq_users[irq]++ == 0u) {
		irq_priorities[irq] = priority;
#ifdef EMBAC_HOST_TEST
		embac_test_irq_enabled[irq] = true;
#else
		NVIC_ClearPendingIRQ((IRQn_Type)irq);
		NVIC_SetPriority((IRQn_Type)irq, priority);
		NVIC_EnableIRQ((IRQn_Type)irq);
#endif
	}
	return EMBAC_OK;
}
void embac_irq_release(uint8_t irq) {
	if (irq < 128u && irq_users[irq] && --irq_users[irq] == 0u) {
#ifdef EMBAC_HOST_TEST
		embac_test_irq_enabled[irq] = false;
#else
		NVIC_DisableIRQ((IRQn_Type)irq);
		NVIC_ClearPendingIRQ((IRQn_Type)irq);
#endif
	}
}
uint8_t embac_exti_irq(unsigned line) {
	static const uint8_t single[] = {EXTI0_IRQn, EXTI1_IRQn, EXTI2_IRQn,
	                                 EXTI3_IRQn, EXTI4_IRQn};
	return line < 5u    ? single[line]
	       : line < 10u ? EXTI9_5_IRQn
	                    : EXTI15_10_IRQn;
}
void embac_dispatch_irq(uint8_t irq) {
	for (unsigned i = 0; i < 2u; ++i)
		if (embac_uart_owners[i] && embac_uarts[i]->irq == irq)
			embac_uart_on_irq(embac_uart_owners[i]);
	for (unsigned i = 0; i < 3u; ++i)
		if (embac_i2c_owners[i] && (embac_i2cs[i]->event_irq == irq ||
		                             embac_i2cs[i]->error_irq == irq))
			embac_i2c_target_on_irq(embac_i2c_owners[i]);
	for (unsigned i = 0; i < 16u; ++i)
		if (embac_dma_owners[i] && embac_dmas[i]->irq == irq)
			embac_dma_channel_on_irq(embac_dma_owners[i]);
	for (unsigned i = 0; i < 16u; ++i)
		if (embac_exti_owners[i] && embac_exti_irq(i) == irq) {
			embac_exti_on_irq();
			break;
		}
}

void embac_device_on_irq(uint32_t irqn) {
	if (irqn < 128u)
		embac_dispatch_irq((uint8_t)irqn);
}
