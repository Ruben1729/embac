#include "internal.h"

stmini_uart_t* stmini_uart_owners[2];
stmini_i2c_t* stmini_i2c_owners[3];
stmini_dma_channel_t* stmini_dma_owners[16];
stmini_dac_channel_t* stmini_dac_owners[2];
stmini_comparator_t* stmini_comp_owners[2];
stmini_exti_input_t* stmini_exti_owners[16];
stmini_clocks_t* stmini_active_clocks;
uint32_t stmini_clock_users;
static const void* pin_owners[128];
static uint8_t irq_users[128], irq_priorities[128];
static stmini_now_ms_fn now_source;
static void* now_user;

const char* stmini_status_string(stmini_status_t status) {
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
uint32_t stmini_lock(void) {
#ifdef STMINI_HOST_TEST
	return 0u;
#else
	uint32_t previous = __get_PRIMASK();
	__disable_irq();
	__DMB();
	return previous;
#endif
}
void stmini_unlock(uint32_t previous) {
#ifdef STMINI_HOST_TEST
	(void)previous;
#else
	__DMB();
	__set_PRIMASK(previous);
#endif
}
stmini_status_t stmini_time_set_source(stmini_now_ms_fn source, void* user) {
	if (source == NULL)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	uint32_t key = stmini_lock();
	if (stmini_active_clocks != NULL) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	now_source = source;
	now_user = user;
	stmini_unlock(key);
	return STMINI_OK;
}
bool stmini_time_ready(void) { return now_source != NULL; }
uint32_t stmini_time_now_ms(void) {
	return now_source != NULL ? now_source(now_user) : 0u;
}
stmini_status_t stmini_timeout_valid(uint32_t ms) {
	if (!stmini_time_ready())
		return STMINI_ERROR_NOT_INITIALIZED;
	return ms <= INT32_MAX ? STMINI_OK : STMINI_ERROR_INVALID_CONFIGURATION;
}
bool stmini_expired(uint32_t start, uint32_t ms) {
	return (uint32_t)(stmini_time_now_ms() - start) >= ms;
}
void stmini_poll(void) {
#ifdef STMINI_HOST_TEST
	stmini_test_poll();
#else
	__NOP();
#endif
}
stmini_status_t stmini_wait_bits(volatile uint32_t* reg, uint32_t mask,
                                 uint32_t value, uint32_t start,
                                 uint32_t timeout_ms) {
	while ((*reg & mask) != value) {
		if (stmini_expired(start, timeout_ms))
			return STMINI_ERROR_TIMEOUT;
		stmini_poll();
	}
	return STMINI_OK;
}
void stmini_clear_flags(volatile uint32_t* clear, volatile uint32_t* status,
                        uint32_t mask) {
#ifdef STMINI_HOST_TEST
	uint32_t before = *status;
	*clear = mask;
	*status = before & ~mask;
#else
	(void)status;
	*clear = mask;
#endif
}
bool stmini_clocks_valid(const stmini_clocks_t* clocks) {
	return clocks != NULL && clocks == stmini_active_clocks &&
	       clocks->_self == clocks;
}
stmini_status_t stmini_clock_acquire(const stmini_clocks_t* clocks) {
	if (!stmini_clocks_valid(clocks))
		return STMINI_ERROR_NOT_INITIALIZED;
	++stmini_clock_users;
	return STMINI_OK;
}
void stmini_clock_release(const stmini_clocks_t* clocks) {
	if (stmini_clocks_valid(clocks) && stmini_clock_users != 0u)
		--stmini_clock_users;
}
bool stmini_device_pin_available(stmini_pin_t pin) {
	return pin < 128u &&
	       (stmini_ports[pin >> 4u].mask & (1u << (pin & 15u))) != 0u;
}
bool stmini_pin_owned(stmini_pin_t pin, const void* owner) {
	return pin < 128u && pin_owners[pin] == owner;
}
stmini_status_t stmini_pin_claim(stmini_pin_t pin, const void* owner,
                                 bool allow_reserved) {
	if (!stmini_device_pin_available(pin) || owner == NULL)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	unsigned port = pin >> 4u, index = pin & 15u;
	if (!allow_reserved && (stmini_ports[port].reserved & (1u << index)))
		return STMINI_ERROR_UNSUPPORTED;
	if (pin_owners[pin] != NULL)
		return STMINI_ERROR_RESOURCE_BUSY;
	pin_owners[pin] = owner;
	RCC->AHB2ENR |= 1u << port;
	(void)RCC->AHB2ENR;
	return STMINI_OK;
}
void stmini_pin_mode(stmini_pin_t pin, uint8_t mode, bool open_drain,
                     stmini_gpio_pull_t pull, stmini_gpio_speed_t speed,
                     uint8_t af) {
	GPIO_TypeDef* port = stmini_ports[pin >> 4u].regs;
	unsigned index = pin & 15u, shift = index * 2u;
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
void stmini_pin_release(stmini_pin_t pin, const void* owner) {
	if (pin < 128u && pin_owners[pin] == owner) {
		stmini_pin_mode(pin, 3u, false, STMINI_GPIO_PULL_NONE,
		                STMINI_GPIO_SPEED_LOW, 0u);
		pin_owners[pin] = NULL;
		unsigned port = pin >> 4u;
		bool used = false;
		for (unsigned i = port * 16u; i < (port + 1u) * 16u; ++i)
			if (pin_owners[i])
				used = true;
		if (!used)
			RCC->AHB2ENR &= ~(1u << port);
	}
}
void stmini_pin_write(stmini_pin_t pin, bool high) {
	GPIO_TypeDef* port = stmini_ports[pin >> 4u].regs;
	uint32_t bit = 1u << (pin & 15u);
	port->BSRR = high ? bit : bit << 16u;
#ifdef STMINI_HOST_TEST
	port->ODR = high ? port->ODR | bit : port->ODR & ~bit;
#endif
}
bool stmini_pin_read(stmini_pin_t pin) {
	return (stmini_ports[pin >> 4u].regs->IDR & (1u << (pin & 15u))) != 0u;
}
bool stmini_owner_used(const void* owner) {
	if (owner == NULL)
		return true;
	if (stmini_active_clocks == owner)
		return true;
	for (unsigned i = 0; i < 128u; ++i)
		if (pin_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 16u; ++i)
		if (stmini_dma_owners[i] == owner || stmini_exti_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 3u; ++i)
		if (stmini_i2c_owners[i] == owner)
			return true;
	for (unsigned i = 0; i < 2u; ++i)
		if (stmini_uart_owners[i] == owner || stmini_dac_owners[i] == owner ||
		    stmini_comp_owners[i] == owner)
			return true;
	return false;
}
const stmini_route_t* stmini_find_route(const stmini_route_t* routes,
                                        size_t count, stmini_pin_t pin,
                                        uint8_t signal) {
	for (size_t i = 0; i < count; ++i)
		if (routes[i].pin == pin && routes[i].signal == signal)
			return &routes[i];
	return NULL;
}
stmini_status_t stmini_irq_acquire(uint8_t irq, uint8_t priority) {
#ifdef STMINI_DEFAULT_IRQ_HANDLERS
	extern void stmini_vectors_link(void);
	stmini_vectors_link();
#endif
	if (irq >= 128u || priority >= 16u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (irq_users[irq] && irq_priorities[irq] != priority)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (irq_users[irq] == UINT8_MAX)
		return STMINI_ERROR_RESOURCE_BUSY;
	if (irq_users[irq]++ == 0u) {
		irq_priorities[irq] = priority;
#ifdef STMINI_HOST_TEST
		stmini_test_irq_enabled[irq] = true;
#else
		NVIC_ClearPendingIRQ((IRQn_Type)irq);
		NVIC_SetPriority((IRQn_Type)irq, priority);
		NVIC_EnableIRQ((IRQn_Type)irq);
#endif
	}
	return STMINI_OK;
}
void stmini_irq_release(uint8_t irq) {
	if (irq < 128u && irq_users[irq] && --irq_users[irq] == 0u) {
#ifdef STMINI_HOST_TEST
		stmini_test_irq_enabled[irq] = false;
#else
		NVIC_DisableIRQ((IRQn_Type)irq);
		NVIC_ClearPendingIRQ((IRQn_Type)irq);
#endif
	}
}
uint8_t stmini_exti_irq(unsigned line) {
	static const uint8_t single[] = {EXTI0_IRQn, EXTI1_IRQn, EXTI2_IRQn,
	                                 EXTI3_IRQn, EXTI4_IRQn};
	return line < 5u    ? single[line]
	       : line < 10u ? EXTI9_5_IRQn
	                    : EXTI15_10_IRQn;
}
void stmini_dispatch_irq(uint8_t irq) {
	for (unsigned i = 0; i < 2u; ++i)
		if (stmini_uart_owners[i] && stmini_uarts[i]->irq == irq)
			stmini_uart_on_irq(stmini_uart_owners[i]);
	for (unsigned i = 0; i < 3u; ++i)
		if (stmini_i2c_owners[i] && (stmini_i2cs[i]->event_irq == irq ||
		                             stmini_i2cs[i]->error_irq == irq))
			stmini_i2c_target_on_irq(stmini_i2c_owners[i]);
	for (unsigned i = 0; i < 16u; ++i)
		if (stmini_dma_owners[i] && stmini_dmas[i]->irq == irq)
			stmini_dma_channel_on_irq(stmini_dma_owners[i]);
	for (unsigned i = 0; i < 16u; ++i)
		if (stmini_exti_owners[i] && stmini_exti_irq(i) == irq) {
			stmini_exti_on_irq();
			break;
		}
}

void stmini_device_on_irq(uint32_t irqn) {
	if (irqn < 128u)
		stmini_dispatch_irq((uint8_t)irqn);
}
