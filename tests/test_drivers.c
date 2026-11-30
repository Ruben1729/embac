#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

#define OK(call) assert((call) == STMINI_OK)
#define EXPECT(call, expected) assert((call) == (expected))
static uint32_t ticks;
static unsigned groups;
static uint32_t now(void* user) {
	(void)user;
	return ticks++;
}
static stmini_clocks_t clocks;
static void passed(const char* name) {
	++groups;
	printf("  %s\n", name);
}

static void clocks_and_failures(void) {
	stmini_clocks_config_t config = stmini_clocks_config(STMINI_RCC);
	stmini_clocks_with_system_source(&config, STMINI_CLOCK_SOURCE_HSI16);
	EXPECT(stmini_clocks_build(&config, &clocks), STMINI_ERROR_NOT_INITIALIZED);
	OK(stmini_time_set_source(now, NULL));
	stmini_clocks_t sentinel, before;
	memset(&sentinel, 0xa5, sizeof(sentinel));
	before = sentinel;
	stmini_clocks_with_hse_crystal_hz(&config, 32000000u);
	stmini_clocks_with_lse_crystal_hz(&config, 32768u);
	stmini_clocks_with_startup_timeout_ms(&config, 4u);
	stmini_test_clocks_ready = false;
	EXPECT(stmini_clocks_build(&config, &sentinel), STMINI_ERROR_TIMEOUT);
	assert(memcmp(&sentinel, &before, sizeof(sentinel)) == 0);
	assert(stmini_active_clocks == NULL);
	stmini_test_clocks_ready = true;
	stmini_clocks_with_startup_timeout_ms(&config, 100u);
	OK(stmini_clocks_build(&config, &clocks));
	assert(stmini_clocks_system_hz(&clocks) == 16000000u);
	assert(stmini_clocks_apb1_hz(&clocks) == 16000000u);
	assert((RCC->CR & RCC_CR_HSERDY) && (RCC->BDCR & RCC_BDCR_LSERDY));
	stmini_clocks_t copy = clocks;
	EXPECT(stmini_clocks_deinit(&copy), STMINI_ERROR_NOT_INITIALIZED);
	EXPECT(stmini_time_set_source(now, NULL), STMINI_ERROR_RESOURCE_BUSY);
	passed(
	    "clock readiness, rollback, lifetime and monotonic-source "
	    "requirements");
}
static void gpio_and_resources(void) {
	stmini_gpio_output_t output = {0};
	stmini_gpio_output_config_t config =
	    stmini_gpio_output_config(STMINI_PIN_PA5);
	stmini_gpio_output_with_initial_level(&config, STMINI_GPIO_HIGH);
	OK(stmini_gpio_output_build(&config, &output));
	assert(GPIOA->ODR & (1u << 5u));
	assert(((GPIOA->MODER >> 10u) & 3u) == 1u);
	stmini_gpio_output_t copy = output;
	EXPECT(stmini_gpio_output_write(&copy, STMINI_GPIO_LOW),
	       STMINI_ERROR_NOT_INITIALIZED);
	EXPECT(stmini_clocks_deinit(&clocks), STMINI_ERROR_RESOURCE_BUSY);
	stmini_gpio_input_t second = {0};
	stmini_gpio_input_config_t input = stmini_gpio_input_config(STMINI_PIN_PA5);
	EXPECT(stmini_gpio_input_build(&input, &second),
	       STMINI_ERROR_RESOURCE_BUSY);
	OK(stmini_gpio_output_write(&output, STMINI_GPIO_LOW));
	assert(!(GPIOA->ODR & (1u << 5u)));
	OK(stmini_gpio_output_deinit(&output));
	input = stmini_gpio_input_config(STMINI_PIN_PA13);
	EXPECT(stmini_gpio_input_build(&input, &second), STMINI_ERROR_UNSUPPORTED);
	assert(!stmini_device_pin_available(STMINI_PIN_PD0));
	stmini_gpio_open_drain_t drain = {0};
	stmini_gpio_open_drain_config_t od =
	    stmini_gpio_open_drain_config(STMINI_PIN_PB7);
	OK(stmini_gpio_open_drain_build(&od, &drain));
	assert(GPIOB->OTYPER & (1u << 7u));
	assert(GPIOB->ODR & (1u << 7u));
	OK(stmini_gpio_open_drain_drive_low(&drain));
	assert(!(GPIOB->ODR & (1u << 7u)));
	OK(stmini_gpio_open_drain_release(&drain));
	assert(GPIOB->ODR & (1u << 7u));
	GPIOB->IDR |= 1u << 7u;
	stmini_gpio_level_t level;
	OK(stmini_gpio_open_drain_read(&drain, &level));
	assert(level == STMINI_GPIO_HIGH);
	OK(stmini_gpio_open_drain_deinit(&drain));
	assert(stmini_clock_users == 0u);
	passed(
	    "GPIO initial state, open drain, pin conflicts, reserved pins and "
	    "copied handles");
}
static stmini_uart_config_t uart_config(stmini_uart_mode_t mode) {
	stmini_uart_config_t config = stmini_uart_config(STMINI_USART1);
	stmini_uart_with_clocks(&config, &clocks);
	stmini_uart_with_tx_pin(&config, STMINI_PIN_PA9);
	stmini_uart_with_rx_pin(&config, STMINI_PIN_PA10);
	stmini_uart_with_baudrate(&config, 115200u);
	stmini_uart_with_mode(&config, mode);
	return config;
}
static void uart_configuration(void) {
	stmini_gpio_input_t occupied = {0};
	stmini_gpio_input_config_t pin = stmini_gpio_input_config(STMINI_PIN_PA10);
	OK(stmini_gpio_input_build(&pin, &occupied));
	stmini_uart_t uart, before;
	memset(&uart, 0xa5, sizeof(uart));
	before = uart;
	stmini_uart_config_t config = uart_config(STMINI_UART_MODE_BLOCKING);
	EXPECT(stmini_uart_build(&config, &uart), STMINI_ERROR_RESOURCE_BUSY);
	assert(memcmp(&uart, &before, sizeof(uart)) == 0);
	stmini_gpio_input_t tx = {0};
	pin = stmini_gpio_input_config(STMINI_PIN_PA9);
	OK(stmini_gpio_input_build(&pin, &tx));
	OK(stmini_gpio_input_deinit(&tx));
	OK(stmini_gpio_input_deinit(&occupied));
	config.baudrate = 0u;
	EXPECT(stmini_uart_build(&config, &uart), STMINI_ERROR_UNSUPPORTED);
	config.baudrate = 115200u;
	OK(stmini_uart_build(&config, &uart));
	assert(USART1->BRR == 139u && USART1->PRESC == 0u);
	assert(((GPIOA->AFR[1] >> 4u) & 15u) == 7u);
	stmini_uart_t other = {0};
	EXPECT(stmini_uart_build(&config, &other), STMINI_ERROR_RESOURCE_BUSY);
	stmini_uart_t copy = uart;
	EXPECT(stmini_uart_deinit(&copy), STMINI_ERROR_NOT_INITIALIZED);
	OK(stmini_uart_deinit(&uart));
	config = stmini_uart_config(STMINI_LPUART1);
	stmini_uart_with_clocks(&config, &clocks);
	stmini_uart_with_tx_pin(&config, STMINI_PIN_PA2);
	stmini_uart_with_rx_pin(&config, STMINI_PIN_PA3);
	OK(stmini_uart_build(&config, &uart));
	assert(LPUART1->BRR == 35556u);
#if defined(STMINI_DEVICE_STM32G473CC)
	assert(((GPIOA->AFR[0] >> 8u) & 15u) == 12u);
#else
	assert(((GPIOA->AFR[0] >> 8u) & 15u) == 8u);
#endif
	OK(stmini_uart_deinit(&uart));
	assert(stmini_clock_users == 0u);
	passed(
	    "UART routes, baud calculation, LPUART differences and multi-pin "
	    "rollback");
}
static void uart_blocking(void) {
	stmini_uart_t uart = {0};
	stmini_uart_config_t config = uart_config(STMINI_UART_MODE_BLOCKING);
	OK(stmini_uart_build(&config, &uart));
	const uint8_t data[] = {0x11, 0x22, 0x33};
	size_t count = 0u;
	OK(stmini_uart_write_blocking(&uart, data, sizeof(data), &count, 100u));
	assert(count == sizeof(data));
	uint8_t received[2] = {0};
	USART1->RDR = 0x5au;
	USART1->ISR |= USART_ISR_RXNE;
	EXPECT(stmini_uart_read_blocking(&uart, received, 2u, &count, 4u),
	       STMINI_ERROR_TIMEOUT);
	assert(count == 1u && received[0] == 0x5au);
	USART1->ISR |= USART_ISR_ORE | USART_ISR_RXNE;
	EXPECT(stmini_uart_read_blocking(&uart, received, 1u, &count, 4u),
	       STMINI_ERROR_OVERFLOW);
	assert(count == 0u);
	ticks = UINT32_MAX - 2u;
	EXPECT(stmini_uart_read_blocking(&uart, received, 1u, &count, 5u),
	       STMINI_ERROR_TIMEOUT);
	assert(count == 0u && ticks < 32u);
	stmini_test_uart_auto_tx = false;
	USART1->ISR &= ~(USART_ISR_TXE | USART_ISR_TC);
	EXPECT(stmini_uart_write_blocking(&uart, data, 1u, &count, 3u),
	       STMINI_ERROR_TIMEOUT);
	assert(count == 0u);
	stmini_test_uart_auto_tx = true;
	OK(stmini_uart_deinit(&uart));
	passed("blocking TX/RX, partial counts, RX errors and deadline wraparound");
}
typedef struct {
	unsigned calls;
	stmini_status_t status;
	size_t count;
	stmini_uart_t* uart;
} completion_t;
static void complete(void* user, stmini_status_t status, size_t count) {
	completion_t* result = user;
	++result->calls;
	result->status = status;
	result->count = count;
	EXPECT(stmini_uart_deinit(result->uart), STMINI_ERROR_RESOURCE_BUSY);
}
static void uart_interrupts(void) {
	stmini_uart_t uart = {0};
	stmini_uart_config_t config = uart_config(STMINI_UART_MODE_INTERRUPT);
	OK(stmini_uart_build(&config, &uart));
	stmini_test_uart_auto_tx = false;
	completion_t tx = {.uart = &uart}, rx = {.uart = &uart};
	uint8_t send[] = {1u, 2u}, receive[3] = {0};
	OK(stmini_uart_write_async(&uart, send, 2u, complete, &tx));
	OK(stmini_uart_read_async(&uart, receive, 3u, complete, &rx));
	EXPECT(stmini_uart_write_async(&uart, send, 1u, complete, &tx),
	       STMINI_ERROR_RESOURCE_BUSY);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE;
	USART1->RDR = 0x31u;
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 0u && rx.calls == 0u && receive[0] == 0x31u);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE;
	USART1->RDR = 0x32u;
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 0u && rx.calls == 0u);
	USART1->ISR |= USART_ISR_FE;
	stmini_device_on_irq(USART1_IRQn);
	assert(rx.calls == 1u && rx.status == STMINI_ERROR_IO && rx.count == 2u);
	assert(tx.calls == 0u);
	USART1->ISR |= USART_ISR_TC;
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && tx.status == STMINI_OK && tx.count == 2u);
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && rx.calls == 1u);
	tx.calls = 0u;
	rx.calls = 0u;
	OK(stmini_uart_write_async(&uart, send, 2u, complete, &tx));
	OK(stmini_uart_read_async(&uart, receive, 3u, complete, &rx));
	EXPECT(stmini_uart_deinit(&uart), STMINI_ERROR_RESOURCE_BUSY);
	/* A failed zero-time abort must retain handles/buffers for recovery. */
	EXPECT(stmini_uart_abort(&uart, 0u), STMINI_ERROR_TIMEOUT);
	assert(tx.calls == 0u && rx.calls == 0u);
	OK(stmini_uart_abort(&uart, 100u));
	assert(tx.calls == 1u && rx.calls == 1u &&
	       tx.status == STMINI_ERROR_CANCELLED &&
	       rx.status == STMINI_ERROR_CANCELLED);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE | USART_ISR_TC;
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && rx.calls == 1u);
	OK(stmini_uart_deinit(&uart));
	stmini_test_uart_auto_tx = true;
	passed(
	    "concurrent interrupt TX/RX, wire completion, callback isolation and "
	    "abort recovery");
}
static void dma_event(stmini_dma_channel_t* channel, uint32_t flags,
                      size_t remaining) {
	channel->_instance->regs->CNDTR = (uint32_t)remaining;
	channel->_instance->controller->ISR |= flags << channel->_instance->shift;
	stmini_device_on_irq(channel->_instance->irq);
}
static void uart_dma(void) {
	stmini_dma_channel_t tx_dma = {0}, rx_dma = {0};
	stmini_dma_channel_config_t dma_config =
	    stmini_dma_channel_config(STMINI_DMA1_CH1);
	OK(stmini_dma_channel_build(&dma_config, &tx_dma));
	dma_config = stmini_dma_channel_config(STMINI_DMA2_CH1);
	OK(stmini_dma_channel_build(&dma_config, &rx_dma));
	stmini_uart_t uart = {0};
	stmini_uart_config_t config = uart_config(STMINI_UART_MODE_DMA);
	stmini_uart_with_tx_dma(&config, &tx_dma);
	stmini_uart_with_rx_dma(&config, &tx_dma);
	EXPECT(stmini_uart_build(&config, &uart),
	       STMINI_ERROR_INVALID_CONFIGURATION);
	stmini_uart_with_rx_dma(&config, &rx_dma);
	OK(stmini_uart_build(&config, &uart));
#if defined(STMINI_DEVICE_STM32G473CC)
	assert(tx_dma._instance->mux->CCR == 25u &&
	       rx_dma._instance->mux->CCR == 24u);
	assert(rx_dma._instance->mux == &stmini_test_mux[8]);
#else
	assert(tx_dma._instance->mux->CCR == 15u &&
	       rx_dma._instance->mux->CCR == 14u);
	assert(rx_dma._instance->mux == &stmini_test_mux[7]);
#endif
	EXPECT(stmini_dma_channel_deinit(&tx_dma), STMINI_ERROR_RESOURCE_BUSY);
	uint8_t send[5] = {0}, receive[5] = {0};
	completion_t tx = {.uart = &uart}, rx = {.uart = &uart};
	EXPECT(stmini_uart_write_async(&uart, send, 65536u, complete, &tx),
	       STMINI_ERROR_UNSUPPORTED);
	assert(tx.calls == 0u);
	OK(stmini_uart_write_async(&uart, send, 5u, complete, &tx));
	assert(tx_dma._instance->regs->CPAR == (uint32_t)(uintptr_t)&USART1->TDR);
	assert(tx_dma._instance->regs->CMAR == (uint32_t)(uintptr_t)send);
	assert((tx_dma._instance->regs->CCR & (DMA_CCR_DIR | DMA_CCR_MINC)) ==
	       (DMA_CCR_DIR | DMA_CCR_MINC));
	OK(stmini_uart_read_async(&uart, receive, 5u, complete, &rx));
	dma_event(&tx_dma, 2u, 0u);
	assert(tx.calls == 0u && (USART1->CR1 & USART_CR1_TCIE));
	USART1->ISR |= USART_ISR_TC;
	stmini_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && tx.status == STMINI_OK && tx.count == 5u);
	dma_event(&rx_dma, 8u, 3u);
	assert(rx.calls == 1u && rx.status == STMINI_ERROR_IO && rx.count == 2u);
	rx.calls = 0u;
	OK(stmini_uart_read_async(&uart, receive, 5u, complete, &rx));
	USART1->ISR |= USART_ISR_ORE;
	dma_event(&rx_dma, 2u, 0u);
	assert(rx.calls == 1u && rx.status == STMINI_ERROR_OVERFLOW);
	stmini_device_on_irq(USART1_IRQn);
	assert(rx.calls == 1u);
	tx.calls = 0u;
	rx.calls = 0u;
	OK(stmini_uart_write_async(&uart, send, 5u, complete, &tx));
	OK(stmini_uart_read_async(&uart, receive, 5u, complete, &rx));
	tx_dma._instance->regs->CNDTR = 2u;
	rx_dma._instance->regs->CNDTR = 4u;
	OK(stmini_uart_abort(&uart, 100u));
	assert(tx.calls == 1u && tx.status == STMINI_ERROR_CANCELLED &&
	       tx.count == 3u);
	assert(rx.calls == 1u && rx.status == STMINI_ERROR_CANCELLED &&
	       rx.count == 1u);
	dma_event(&tx_dma, 2u, 0u);
	dma_event(&rx_dma, 2u, 0u);
	assert(tx.calls == 1u && rx.calls == 1u);
	OK(stmini_uart_deinit(&uart));
	OK(stmini_dma_channel_deinit(&rx_dma));
	OK(stmini_dma_channel_deinit(&tx_dma));
	assert(stmini_clock_users == 0u);
	passed(
	    "DMA composition, device request IDs, final TC, errors, bounds and "
	    "cancellation");
}
static void exti_shared_vectors(void) {
	stmini_exti_input_t a = {0}, b = {0}, other = {0};
	stmini_exti_input_config_t config =
	    stmini_exti_input_config(STMINI_PIN_PA5);
	OK(stmini_exti_input_build(&config, &a));
	config = stmini_exti_input_config(STMINI_PIN_PB5);
	EXPECT(stmini_exti_input_build(&config, &other),
	       STMINI_ERROR_RESOURCE_BUSY);
	config = stmini_exti_input_config(STMINI_PIN_PA6);
	config.interrupt_priority = 7u;
	EXPECT(stmini_exti_input_build(&config, &b), STMINI_ERROR_RESOURCE_BUSY);
	config.interrupt_priority = 8u;
	OK(stmini_exti_input_build(&config, &b));
	EXTI->PR1 |= (1u << 5u) | (1u << 6u);
	stmini_device_on_irq(EXTI9_5_IRQn);
	assert(a._events == 1u && b._events == 1u &&
	       !(EXTI->PR1 & ((1u << 5u) | (1u << 6u))));
	GPIOA->IDR &= ~(1u << 5u);
	OK(stmini_exti_input_wait_for_level(&a, STMINI_GPIO_LOW, 0u));
	GPIOA->IDR |= 1u << 5u;
	EXPECT(stmini_exti_input_wait_for_level(&a, STMINI_GPIO_LOW, 3u),
	       STMINI_ERROR_TIMEOUT);
	OK(stmini_exti_input_deinit(&a));
	assert(stmini_test_irq_enabled[EXTI9_5_IRQn]);
	OK(stmini_exti_input_deinit(&b));
	assert(!stmini_test_irq_enabled[EXTI9_5_IRQn]);
	assert(stmini_clock_users == 0u);
	passed(
	    "EXTI line conflicts, shared-vector priority/lifetime and bounded "
	    "waits");
}
/* I2C wire script: the test controls hardware events, not driver internals. */
typedef enum {
	SCRIPT_WRITE,
	SCRIPT_READ,
	SCRIPT_TARGET_RX,
	SCRIPT_TARGET_TX,
	SCRIPT_NACK,
	SCRIPT_ARLO
} script_mode_t;
static struct {
	I2C_TypeDef* regs;
	script_mode_t mode;
	uint8_t data[320];
	size_t count, limit, chunk;
	bool started, present, reload;
} wire;
static void wire_poll(void) {
	I2C_TypeDef* r = wire.regs;
	if (wire.mode == SCRIPT_NACK || wire.mode == SCRIPT_ARLO) {
		if (r->CR2 & I2C_CR2_START) {
			r->CR2 &= ~I2C_CR2_START;
			r->ISR |= wire.mode == SCRIPT_NACK ? I2C_ISR_NACKF | I2C_ISR_STOPF
			                                   : I2C_ISR_ARLO | I2C_ISR_BUSY;
		}
		return;
	}
	bool master = wire.mode == SCRIPT_WRITE || wire.mode == SCRIPT_READ;
	bool read = wire.mode == SCRIPT_READ || wire.mode == SCRIPT_TARGET_RX;
	uint32_t ready = read ? I2C_ISR_RXNE : I2C_ISR_TXIS;
	if (master && (r->CR2 & I2C_CR2_START)) {
		wire.started = true;
		r->CR2 &= ~I2C_CR2_START;
		r->ISR |= I2C_ISR_BUSY;
		wire.chunk = (r->CR2 & I2C_CR2_NBYTES) >> I2C_CR2_NBYTES_Pos;
	}
	if (master && !wire.started)
		return;
	if (wire.present && !(r->ISR & ready)) {
		if (!read)
			wire.data[wire.count] = (uint8_t)r->TXDR;
		++wire.count;
		wire.present = false;
		if (master)
			--wire.chunk;
	}
	if (master && wire.reload && !(r->ISR & I2C_ISR_TCR)) {
		wire.chunk = (r->CR2 & I2C_CR2_NBYTES) >> I2C_CR2_NBYTES_Pos;
		wire.reload = false;
	}
	if (wire.count == wire.limit) {
		r->ISR |= I2C_ISR_STOPF;
		r->ISR &= ~I2C_ISR_BUSY;
		if (wire.mode == SCRIPT_TARGET_TX)
			r->ISR |= I2C_ISR_NACKF;
		return;
	}
	if (master && !wire.chunk) {
		r->ISR |= I2C_ISR_TCR;
		wire.reload = true;
		return;
	}
	if (!wire.present) {
		if (read)
			r->RXDR = wire.data[wire.count];
		r->ISR |= ready;
		wire.present = true;
	}
}
static void i2c_transfers(void) {
	stmini_i2c_controller_t controller = {0};
	stmini_i2c_controller_config_t config =
	    stmini_i2c_controller_config(STMINI_I2C1);
	config.clocks = &clocks;
	config.scl_pin = STMINI_PIN_PB8;
	config.sda_pin = STMINI_PIN_PB9;
	config.bus_frequency_hz = 0u;
	EXPECT(stmini_i2c_controller_build(&config, &controller),
	       STMINI_ERROR_UNSUPPORTED);
	config.bus_frequency_hz = 100000u;
	OK(stmini_i2c_controller_build(&config, &controller));
	assert(controller._actual_hz > 80000u && controller._actual_hz <= 100000u);
	wire.regs = I2C1;
	wire.mode = SCRIPT_WRITE;
	wire.limit = 300u;
	wire.count = 0u;
	wire.started = false;
	wire.present = false;
	wire.reload = false;
	stmini_test_poll_hook = wire_poll;
	uint8_t data[300], received[4] = {0};
	for (unsigned i = 0; i < 300u; ++i)
		data[i] = (uint8_t)i;
	size_t count;
	OK(stmini_i2c_controller_write(&controller, 0x42u, data, 300u, &count,
	                               5000u));
	assert(count == 300u && memcmp(wire.data, data, 300u) == 0);
	wire.mode = SCRIPT_READ;
	wire.limit = 4u;
	wire.count = 0u;
	wire.started = false;
	wire.present = false;
	wire.reload = false;
	memcpy(wire.data, data, 4u);
	OK(stmini_i2c_controller_read(&controller, 0x42u, received, 4u, &count,
	                              100u));
	assert(count == 4u && memcmp(received, data, 4u) == 0);
	wire.mode = SCRIPT_NACK;
	wire.started = false;
	EXPECT(
	    stmini_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 100u),
	    STMINI_ERROR_NACK);
	assert(count == 0u);
	wire.mode = SCRIPT_ARLO;
	EXPECT(
	    stmini_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 100u),
	    STMINI_ERROR_ARBITRATION_LOST);
	assert(!(I2C1->CR2 & I2C_CR2_STOP));
	I2C1->ISR = 0u;
	stmini_test_poll_hook = NULL;
	EXPECT(
	    stmini_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 3u),
	    STMINI_ERROR_TIMEOUT);
	assert(count == 0u && !(I2C1->ISR & I2C_ISR_BUSY));
	OK(stmini_i2c_controller_deinit(&controller));
	config.bus_frequency_hz = 400000u;
	EXPECT(stmini_i2c_controller_build(&config, &controller),
	       STMINI_ERROR_UNSUPPORTED);
	stmini_i2c_controller_with_rise_time_ns(&config, 300u);
	stmini_i2c_controller_with_fall_time_ns(&config, 100u);
	OK(stmini_i2c_controller_build(&config, &controller));
	assert(controller._actual_hz > 300000u && controller._actual_hz <= 400000u);
	OK(stmini_i2c_controller_deinit(&controller));
	passed(
	    "I2C timing validation, >255-byte reload, read, NACK, arbitration and "
	    "timeout");
}
static void i2c_target(void) {
	stmini_i2c_target_t target = {0};
#if defined(STMINI_DEVICE_STM32G473CC)
	stmini_i2c_target_config_t config = stmini_i2c_target_config(STMINI_I2C2);
	config.scl_pin = STMINI_PIN_PA9;
	config.sda_pin = STMINI_PIN_PA8;
	I2C_TypeDef* regs = I2C2;
#else
	stmini_i2c_target_config_t config = stmini_i2c_target_config(STMINI_I2C1);
	config.scl_pin = STMINI_PIN_PB8;
	config.sda_pin = STMINI_PIN_PB9;
	I2C_TypeDef* regs = I2C1;
#endif
	config.clocks = &clocks;
	config.address_7bit = 0x42u;
	OK(stmini_i2c_target_build(&config, &target));
	assert((regs->OAR1 >> 1u & 0x7fu) == 0x42u);
	regs->ISR = I2C_ISR_ADDR;
	stmini_i2c_direction_t direction;
	OK(stmini_i2c_target_wait_address(&target, &direction, 0u));
	assert(direction == STMINI_I2C_WRITE_TO_TARGET);
	assert(regs->ISR & I2C_ISR_ADDR);
	wire.regs = regs;
	wire.mode = SCRIPT_TARGET_RX;
	wire.limit = 3u;
	wire.count = 0u;
	wire.present = false;
	wire.data[0] = 0x12u;
	wire.data[1] = 0x34u;
	wire.data[2] = 0x56u;
	stmini_test_poll_hook = wire_poll;
	uint8_t data[4] = {0};
	size_t count;
	OK(stmini_i2c_target_receive(&target, data, 4u, &count, 100u));
	assert(count == 3u && data[2] == 0x56u);
	regs->ISR = I2C_ISR_ADDR | I2C_ISR_DIR;
	wire.mode = SCRIPT_TARGET_TX;
	wire.limit = 2u;
	wire.count = 0u;
	wire.present = false;
	const uint8_t reply[] = {0xaau, 0xbbu, 0xccu};
	OK(stmini_i2c_target_transmit(&target, reply, 3u, &count, 100u));
	assert(count == 2u && wire.data[0] == 0xaau && wire.data[1] == 0xbbu);
	regs->ISR = I2C_ISR_ADDR;
	wire.mode = SCRIPT_TARGET_RX;
	wire.limit = 3u;
	wire.count = 0u;
	wire.present = false;
	data[2] = 0xccu;
	EXPECT(stmini_i2c_target_receive(&target, data, 2u, &count, 100u),
	       STMINI_ERROR_OVERFLOW);
	assert(count == 2u && data[2] == 0xccu);
	regs->ISR = I2C_ISR_ADDR;
	stmini_test_poll_hook = NULL;
	EXPECT(stmini_i2c_target_receive(&target, data, 4u, &count, 3u),
	       STMINI_ERROR_TIMEOUT);
	assert(!target._address_pending);
	OK(stmini_i2c_target_deinit(&target));
	assert(stmini_clock_users == 0u);
	passed(
	    "I2C target address stretching, variable-length RX/TX and timeout "
	    "recovery");
}
static void analog(void) {
	stmini_dac_channel_t first = {0}, second = {0};
	stmini_dac_channel_config_t config =
	    stmini_dac_channel_config(STMINI_DAC3_CH1);
#if defined(STMINI_DEVICE_STM32G473CC)
	config.initial_value_raw = 512u;
	OK(stmini_dac_channel_build(&config, &first));
	config.instance = STMINI_DAC3_CH2;
	config.initial_value_raw = 1024u;
	OK(stmini_dac_channel_build(&config, &second));
	assert((DAC3->CR & (DAC_CR_EN1 | DAC_CR_EN2)) == (DAC_CR_EN1 | DAC_CR_EN2));
	EXPECT(stmini_dac_channel_write_raw(&first, 4096u, 20u),
	       STMINI_ERROR_INVALID_CONFIGURATION);
	stmini_comparator_t comp = {0};
	stmini_comparator_config_t comparison =
	    stmini_comparator_config(STMINI_COMP1);
	comparison.positive_pin = STMINI_PIN_PA1;
	comparison.output_pin = STMINI_PIN_PA6;
	comparison.negative_dac = &second;
	EXPECT(stmini_comparator_build(&comparison, &comp),
	       STMINI_ERROR_INVALID_CONFIGURATION);
	comparison.negative_dac = &first;
	OK(stmini_comparator_build(&comparison, &comp));
	assert((COMP1->CSR & COMP_CSR_INMSEL) == COMP_CSR_INMSEL_2);
	EXPECT(stmini_dac_channel_deinit(&first), STMINI_ERROR_RESOURCE_BUSY);
	OK(stmini_dac_channel_write_raw(&first, 600u, 20u));
	assert(DAC3->DHR12R1 == 600u);
	COMP1->CSR |= COMP_CSR_VALUE;
	stmini_comparator_level_t level;
	OK(stmini_comparator_read(&comp, &level));
	assert(level == STMINI_COMPARATOR_HIGH);
	OK(stmini_comparator_deinit(&comp));
	OK(stmini_dac_channel_deinit(&first));
	assert(DAC3->CR & DAC_CR_EN2);
	OK(stmini_dac_channel_deinit(&second));
#else
	(void)second;
	EXPECT(stmini_dac_channel_build(&config, &first), STMINI_ERROR_UNSUPPORTED);
	stmini_comparator_t comp = {0};
	stmini_comparator_config_t comparison =
	    stmini_comparator_config(STMINI_COMP1);
	EXPECT(stmini_comparator_build(&comparison, &comp),
	       STMINI_ERROR_UNSUPPORTED);
#endif
	assert(stmini_clock_users == 0u);
	passed(
	    "DAC/comparator routing, reference ownership and device capabilities");
}
static void broken_clock_switch(void) {
	RCC->CFGR &=
	    ~RCC_CFGR_SWS; /* Neither old nor requested source is acknowledged. */
}
static void unrecoverable_clock_fault(void) {
	stmini_clocks_config_t config = stmini_clocks_config(STMINI_RCC);
	config.hse_crystal_hz = 32000000u;
	config.system_source = STMINI_CLOCK_SOURCE_HSE;
	config.startup_timeout_ms = 4u;
	stmini_clocks_t before = clocks;
	stmini_test_poll_hook = broken_clock_switch;
	EXPECT(stmini_clocks_build(&config, &clocks), STMINI_ERROR_IO);
	assert(memcmp(&before, &clocks, sizeof(clocks)) == 0);
	EXPECT(stmini_clocks_build(&config, &clocks), STMINI_ERROR_IO);
	stmini_gpio_input_t pin = {0};
	stmini_gpio_input_config_t input = stmini_gpio_input_config(STMINI_PIN_PA0);
	EXPECT(stmini_gpio_input_build(&input, &pin), STMINI_ERROR_NOT_INITIALIZED);
	stmini_test_poll_hook = NULL;
	passed("unrecoverable clock rollback blocks unsafe peripheral reuse");
}
int main(void) {
	stmini_test_reset();
	printf("Testing %s\n", stmini_device_name());
	clocks_and_failures();
	gpio_and_resources();
	uart_configuration();
	uart_blocking();
	uart_interrupts();
	uart_dma();
	exti_shared_vectors();
	i2c_transfers();
	i2c_target();
	analog();
	assert(stmini_clock_users == 0u);
	OK(stmini_clocks_deinit(&clocks));
	assert(stmini_active_clocks == NULL);
	stmini_clocks_config_t hse = stmini_clocks_config(STMINI_RCC);
	hse.hse_crystal_hz = 32000000u;
	hse.system_source = STMINI_CLOCK_SOURCE_HSE;
	hse.ahb_divider = 2u;
	hse.apb1_divider = 2u;
	hse.apb2_divider = 4u;
	OK(stmini_clocks_build(&hse, &clocks));
	assert(stmini_clocks_system_hz(&clocks) == 32000000u);
	assert(stmini_clocks_ahb_hz(&clocks) == 16000000u);
	assert(stmini_clocks_apb1_hz(&clocks) == 8000000u);
	assert(stmini_clocks_apb2_hz(&clocks) == 4000000u);
	OK(stmini_clocks_deinit(&clocks));
	passed("HSE system source and independent AHB/APB dividers");
#if defined(STMINI_DEVICE_STM32WB35CE)
	stmini_clocks_config_t fast = stmini_clocks_config(STMINI_RCC);
	fast.hse_crystal_hz = 32000000u;
	fast.system_source = STMINI_CLOCK_SOURCE_WB_PLL64;
	OK(stmini_clocks_build(&fast, &clocks));
	assert(stmini_clocks_system_hz(&clocks) == 64000000u &&
	       stmini_clocks_apb1_hz(&clocks) == 64000000u);
	assert((FLASH->ACR & FLASH_ACR_LATENCY) >= 3u);
	assert((RCC->EXTCFGR & RCC_EXTCFGR_C2HPRE) ==
	       (8u << RCC_EXTCFGR_C2HPRE_Pos));
	assert((RCC->PLLCFGR & RCC_PLLCFGR_PLLR) == RCC_PLLCFGR_PLLR_0);
	OK(stmini_clocks_deinit(&clocks));
	assert(!(RCC->CR & RCC_CR_PLLON));
	passed("64 MHz WB PLL, safe flash latency and 32 MHz CPU2 divider");
#endif
	unrecoverable_clock_fault();
	printf("%u driver test groups passed\n", groups);
	return 0;
}
