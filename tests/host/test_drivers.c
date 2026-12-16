#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

#define OK(call) assert((call) == EMBAC_OK)
#define EXPECT(call, expected) assert((call) == (expected))
static uint32_t ticks;
static unsigned groups;
static uint32_t now(void* user) {
	(void)user;
	return ticks++;
}
static embac_clocks_t clocks;
static void passed(const char* name) {
	++groups;
	printf("  %s\n", name);
}

static void clocks_and_failures(void) {
	embac_clocks_config_t config = embac_clocks_config(EMBAC_RCC);
	embac_clocks_with_system_source(&config, EMBAC_CLOCK_SOURCE_HSI16);
	EXPECT(embac_clocks_build(&config, &clocks), EMBAC_ERROR_NOT_INITIALIZED);
	OK(embac_time_set_source(now, NULL));
	embac_clocks_t sentinel, before;
	memset(&sentinel, 0xa5, sizeof(sentinel));
	before = sentinel;
	embac_clocks_with_hse_crystal_hz(&config, 32000000u);
	embac_clocks_with_lse_crystal_hz(&config, 32768u);
	embac_clocks_with_startup_timeout_ms(&config, 4u);
	embac_test_clocks_ready = false;
	EXPECT(embac_clocks_build(&config, &sentinel), EMBAC_ERROR_TIMEOUT);
	assert(memcmp(&sentinel, &before, sizeof(sentinel)) == 0);
	assert(embac_active_clocks == NULL);
	embac_test_clocks_ready = true;
	embac_clocks_with_startup_timeout_ms(&config, 100u);
	OK(embac_clocks_build(&config, &clocks));
	assert(embac_clocks_system_hz(&clocks) == 16000000u);
	assert(embac_clocks_apb1_hz(&clocks) == 16000000u);
	assert((RCC->CR & RCC_CR_HSERDY) && (RCC->BDCR & RCC_BDCR_LSERDY));
	embac_clocks_t copy = clocks;
	EXPECT(embac_clocks_deinit(&copy), EMBAC_ERROR_NOT_INITIALIZED);
	EXPECT(embac_time_set_source(now, NULL), EMBAC_ERROR_RESOURCE_BUSY);
	passed(
	    "clock readiness, rollback, lifetime and monotonic-source "
	    "requirements");
}
static void gpio_and_resources(void) {
	embac_gpio_output_t output = {0};
	embac_gpio_output_config_t config =
	    embac_gpio_output_config(EMBAC_PIN_PA5);
	embac_gpio_output_with_initial_level(&config, EMBAC_GPIO_HIGH);
	OK(embac_gpio_output_build(&config, &output));
	assert(GPIOA->ODR & (1u << 5u));
	assert(((GPIOA->MODER >> 10u) & 3u) == 1u);
	embac_gpio_output_t copy = output;
	EXPECT(embac_gpio_output_write(&copy, EMBAC_GPIO_LOW),
	       EMBAC_ERROR_NOT_INITIALIZED);
	EXPECT(embac_clocks_deinit(&clocks), EMBAC_ERROR_RESOURCE_BUSY);
	embac_gpio_input_t second = {0};
	embac_gpio_input_config_t input = embac_gpio_input_config(EMBAC_PIN_PA5);
	EXPECT(embac_gpio_input_build(&input, &second),
	       EMBAC_ERROR_RESOURCE_BUSY);
	OK(embac_gpio_output_write(&output, EMBAC_GPIO_LOW));
	assert(!(GPIOA->ODR & (1u << 5u)));
	OK(embac_gpio_output_deinit(&output));
	input = embac_gpio_input_config(EMBAC_PIN_PA13);
	EXPECT(embac_gpio_input_build(&input, &second), EMBAC_ERROR_UNSUPPORTED);
	assert(!embac_device_pin_available(EMBAC_PIN_PD0));
	embac_gpio_open_drain_t drain = {0};
	embac_gpio_open_drain_config_t od =
	    embac_gpio_open_drain_config(EMBAC_PIN_PB7);
	OK(embac_gpio_open_drain_build(&od, &drain));
	assert(GPIOB->OTYPER & (1u << 7u));
	assert(GPIOB->ODR & (1u << 7u));
	OK(embac_gpio_open_drain_drive_low(&drain));
	assert(!(GPIOB->ODR & (1u << 7u)));
	OK(embac_gpio_open_drain_release(&drain));
	assert(GPIOB->ODR & (1u << 7u));
	GPIOB->IDR |= 1u << 7u;
	embac_gpio_level_t level;
	OK(embac_gpio_open_drain_read(&drain, &level));
	assert(level == EMBAC_GPIO_HIGH);
	OK(embac_gpio_open_drain_deinit(&drain));
	assert(embac_clock_users == 0u);
	passed(
	    "GPIO initial state, open drain, pin conflicts, reserved pins and "
	    "copied handles");
}
static embac_uart_config_t uart_config(embac_uart_mode_t mode) {
	embac_uart_config_t config = embac_uart_config(EMBAC_USART1);
	embac_uart_with_clocks(&config, &clocks);
	embac_uart_with_tx_pin(&config, EMBAC_PIN_PA9);
	embac_uart_with_rx_pin(&config, EMBAC_PIN_PA10);
	embac_uart_with_baudrate(&config, 115200u);
	embac_uart_with_mode(&config, mode);
	return config;
}
static void uart_configuration(void) {
	embac_gpio_input_t occupied = {0};
	embac_gpio_input_config_t pin = embac_gpio_input_config(EMBAC_PIN_PA10);
	OK(embac_gpio_input_build(&pin, &occupied));
	embac_uart_t uart, before;
	memset(&uart, 0xa5, sizeof(uart));
	before = uart;
	embac_uart_config_t config = uart_config(EMBAC_UART_MODE_BLOCKING);
	EXPECT(embac_uart_build(&config, &uart), EMBAC_ERROR_RESOURCE_BUSY);
	assert(memcmp(&uart, &before, sizeof(uart)) == 0);
	embac_gpio_input_t tx = {0};
	pin = embac_gpio_input_config(EMBAC_PIN_PA9);
	OK(embac_gpio_input_build(&pin, &tx));
	OK(embac_gpio_input_deinit(&tx));
	OK(embac_gpio_input_deinit(&occupied));
	config.baudrate = 0u;
	EXPECT(embac_uart_build(&config, &uart), EMBAC_ERROR_UNSUPPORTED);
	config.baudrate = 115200u;
	OK(embac_uart_build(&config, &uart));
	assert(USART1->BRR == 139u && USART1->PRESC == 0u);
	assert(((GPIOA->AFR[1] >> 4u) & 15u) == 7u);
	embac_uart_t other = {0};
	EXPECT(embac_uart_build(&config, &other), EMBAC_ERROR_RESOURCE_BUSY);
	embac_uart_t copy = uart;
	EXPECT(embac_uart_deinit(&copy), EMBAC_ERROR_NOT_INITIALIZED);
	OK(embac_uart_deinit(&uart));
	config = embac_uart_config(EMBAC_LPUART1);
	embac_uart_with_clocks(&config, &clocks);
	embac_uart_with_tx_pin(&config, EMBAC_PIN_PA2);
	embac_uart_with_rx_pin(&config, EMBAC_PIN_PA3);
	OK(embac_uart_build(&config, &uart));
	assert(LPUART1->BRR == 35556u);
#if defined(EMBAC_DEVICE_STM32G473CC)
	assert(((GPIOA->AFR[0] >> 8u) & 15u) == 12u);
#else
	assert(((GPIOA->AFR[0] >> 8u) & 15u) == 8u);
#endif
	OK(embac_uart_deinit(&uart));
	assert(embac_clock_users == 0u);
	passed(
	    "UART routes, baud calculation, LPUART differences and multi-pin "
	    "rollback");
}
static void uart_blocking(void) {
	embac_uart_t uart = {0};
	embac_uart_config_t config = uart_config(EMBAC_UART_MODE_BLOCKING);
	OK(embac_uart_build(&config, &uart));
	const uint8_t data[] = {0x11, 0x22, 0x33};
	size_t count = 0u;
	OK(embac_uart_write_blocking(&uart, data, sizeof(data), &count, 100u));
	assert(count == sizeof(data));
	uint8_t received[2] = {0};
	USART1->RDR = 0x5au;
	USART1->ISR |= USART_ISR_RXNE;
	EXPECT(embac_uart_read_blocking(&uart, received, 2u, &count, 4u),
	       EMBAC_ERROR_TIMEOUT);
	assert(count == 1u && received[0] == 0x5au);
	USART1->ISR |= USART_ISR_ORE | USART_ISR_RXNE;
	EXPECT(embac_uart_read_blocking(&uart, received, 1u, &count, 4u),
	       EMBAC_ERROR_OVERFLOW);
	assert(count == 0u);
	ticks = UINT32_MAX - 2u;
	EXPECT(embac_uart_read_blocking(&uart, received, 1u, &count, 5u),
	       EMBAC_ERROR_TIMEOUT);
	assert(count == 0u && ticks < 32u);
	embac_test_uart_auto_tx = false;
	USART1->ISR &= ~(USART_ISR_TXE | USART_ISR_TC);
	EXPECT(embac_uart_write_blocking(&uart, data, 1u, &count, 3u),
	       EMBAC_ERROR_TIMEOUT);
	assert(count == 0u);
	embac_test_uart_auto_tx = true;
	OK(embac_uart_deinit(&uart));
	passed("blocking TX/RX, partial counts, RX errors and deadline wraparound");
}
typedef struct {
	unsigned calls;
	embac_status_t status;
	size_t count;
	embac_uart_t* uart;
} completion_t;
static void complete(void* user, embac_status_t status, size_t count) {
	completion_t* result = user;
	++result->calls;
	result->status = status;
	result->count = count;
	EXPECT(embac_uart_deinit(result->uart), EMBAC_ERROR_RESOURCE_BUSY);
}
static void uart_interrupts(void) {
	embac_uart_t uart = {0};
	embac_uart_config_t config = uart_config(EMBAC_UART_MODE_INTERRUPT);
	OK(embac_uart_build(&config, &uart));
	embac_test_uart_auto_tx = false;
	completion_t tx = {.uart = &uart}, rx = {.uart = &uart};
	uint8_t send[] = {1u, 2u}, receive[3] = {0};
	OK(embac_uart_write_async(&uart, send, 2u, complete, &tx));
	OK(embac_uart_read_async(&uart, receive, 3u, complete, &rx));
	EXPECT(embac_uart_write_async(&uart, send, 1u, complete, &tx),
	       EMBAC_ERROR_RESOURCE_BUSY);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE;
	USART1->RDR = 0x31u;
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 0u && rx.calls == 0u && receive[0] == 0x31u);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE;
	USART1->RDR = 0x32u;
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 0u && rx.calls == 0u);
	USART1->ISR |= USART_ISR_FE;
	embac_device_on_irq(USART1_IRQn);
	assert(rx.calls == 1u && rx.status == EMBAC_ERROR_IO && rx.count == 2u);
	assert(tx.calls == 0u);
	USART1->ISR |= USART_ISR_TC;
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && tx.status == EMBAC_OK && tx.count == 2u);
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && rx.calls == 1u);
	tx.calls = 0u;
	rx.calls = 0u;
	OK(embac_uart_write_async(&uart, send, 2u, complete, &tx));
	OK(embac_uart_read_async(&uart, receive, 3u, complete, &rx));
	EXPECT(embac_uart_deinit(&uart), EMBAC_ERROR_RESOURCE_BUSY);
	/* A failed zero-time abort must retain handles/buffers for recovery. */
	EXPECT(embac_uart_abort(&uart, 0u), EMBAC_ERROR_TIMEOUT);
	assert(tx.calls == 0u && rx.calls == 0u);
	OK(embac_uart_abort(&uart, 100u));
	assert(tx.calls == 1u && rx.calls == 1u &&
	       tx.status == EMBAC_ERROR_CANCELLED &&
	       rx.status == EMBAC_ERROR_CANCELLED);
	USART1->ISR |= USART_ISR_TXE | USART_ISR_RXNE | USART_ISR_TC;
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && rx.calls == 1u);
	OK(embac_uart_deinit(&uart));
	embac_test_uart_auto_tx = true;
	passed(
	    "concurrent interrupt TX/RX, wire completion, callback isolation and "
	    "abort recovery");
}
static void dma_event(embac_dma_channel_t* channel, uint32_t flags,
                      size_t remaining) {
	channel->_instance->regs->CNDTR = (uint32_t)remaining;
	channel->_instance->controller->ISR |= flags << channel->_instance->shift;
	embac_device_on_irq(channel->_instance->irq);
}
static void uart_dma(void) {
	embac_dma_channel_t tx_dma = {0}, rx_dma = {0};
	embac_dma_channel_config_t dma_config =
	    embac_dma_channel_config(EMBAC_DMA1_CH1);
	OK(embac_dma_channel_build(&dma_config, &tx_dma));
	dma_config = embac_dma_channel_config(EMBAC_DMA2_CH1);
	OK(embac_dma_channel_build(&dma_config, &rx_dma));
	embac_uart_t uart = {0};
	embac_uart_config_t config = uart_config(EMBAC_UART_MODE_DMA);
	embac_uart_with_tx_dma(&config, &tx_dma);
	embac_uart_with_rx_dma(&config, &tx_dma);
	EXPECT(embac_uart_build(&config, &uart),
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	embac_uart_with_rx_dma(&config, &rx_dma);
	OK(embac_uart_build(&config, &uart));
#if defined(EMBAC_DEVICE_STM32G473CC)
	assert(tx_dma._instance->mux->CCR == 25u &&
	       rx_dma._instance->mux->CCR == 24u);
	assert(rx_dma._instance->mux == &embac_test_mux[8]);
#else
	assert(tx_dma._instance->mux->CCR == 15u &&
	       rx_dma._instance->mux->CCR == 14u);
	assert(rx_dma._instance->mux == &embac_test_mux[7]);
#endif
	EXPECT(embac_dma_channel_deinit(&tx_dma), EMBAC_ERROR_RESOURCE_BUSY);
	uint8_t send[5] = {0}, receive[5] = {0};
	completion_t tx = {.uart = &uart}, rx = {.uart = &uart};
	EXPECT(embac_uart_write_async(&uart, send, 65536u, complete, &tx),
	       EMBAC_ERROR_UNSUPPORTED);
	assert(tx.calls == 0u);
	OK(embac_uart_write_async(&uart, send, 5u, complete, &tx));
	assert(tx_dma._instance->regs->CPAR == (uint32_t)(uintptr_t)&USART1->TDR);
	assert(tx_dma._instance->regs->CMAR == (uint32_t)(uintptr_t)send);
	assert((tx_dma._instance->regs->CCR & (DMA_CCR_DIR | DMA_CCR_MINC)) ==
	       (DMA_CCR_DIR | DMA_CCR_MINC));
	OK(embac_uart_read_async(&uart, receive, 5u, complete, &rx));
	dma_event(&tx_dma, 2u, 0u);
	assert(tx.calls == 0u && (USART1->CR1 & USART_CR1_TCIE));
	USART1->ISR |= USART_ISR_TC;
	embac_device_on_irq(USART1_IRQn);
	assert(tx.calls == 1u && tx.status == EMBAC_OK && tx.count == 5u);
	dma_event(&rx_dma, 8u, 3u);
	assert(rx.calls == 1u && rx.status == EMBAC_ERROR_IO && rx.count == 2u);
	rx.calls = 0u;
	OK(embac_uart_read_async(&uart, receive, 5u, complete, &rx));
	USART1->ISR |= USART_ISR_ORE;
	dma_event(&rx_dma, 2u, 0u);
	assert(rx.calls == 1u && rx.status == EMBAC_ERROR_OVERFLOW);
	embac_device_on_irq(USART1_IRQn);
	assert(rx.calls == 1u);
	tx.calls = 0u;
	rx.calls = 0u;
	OK(embac_uart_write_async(&uart, send, 5u, complete, &tx));
	OK(embac_uart_read_async(&uart, receive, 5u, complete, &rx));
	tx_dma._instance->regs->CNDTR = 2u;
	rx_dma._instance->regs->CNDTR = 4u;
	OK(embac_uart_abort(&uart, 100u));
	assert(tx.calls == 1u && tx.status == EMBAC_ERROR_CANCELLED &&
	       tx.count == 3u);
	assert(rx.calls == 1u && rx.status == EMBAC_ERROR_CANCELLED &&
	       rx.count == 1u);
	dma_event(&tx_dma, 2u, 0u);
	dma_event(&rx_dma, 2u, 0u);
	assert(tx.calls == 1u && rx.calls == 1u);
	OK(embac_uart_deinit(&uart));
	OK(embac_dma_channel_deinit(&rx_dma));
	OK(embac_dma_channel_deinit(&tx_dma));
	assert(embac_clock_users == 0u);
	passed(
	    "DMA composition, device request IDs, final TC, errors, bounds and "
	    "cancellation");
}
static void exti_shared_vectors(void) {
	embac_exti_input_t a = {0}, b = {0}, other = {0};
	embac_exti_input_config_t config =
	    embac_exti_input_config(EMBAC_PIN_PA5);
	OK(embac_exti_input_build(&config, &a));
	config = embac_exti_input_config(EMBAC_PIN_PB5);
	EXPECT(embac_exti_input_build(&config, &other),
	       EMBAC_ERROR_RESOURCE_BUSY);
	config = embac_exti_input_config(EMBAC_PIN_PA6);
	config.interrupt_priority = 7u;
	EXPECT(embac_exti_input_build(&config, &b), EMBAC_ERROR_RESOURCE_BUSY);
	config.interrupt_priority = 4u;
	OK(embac_exti_input_build(&config, &b));
	EXTI->PR1 |= (1u << 5u) | (1u << 6u);
	embac_device_on_irq(EXTI9_5_IRQn);
	assert(a._events == 1u && b._events == 1u &&
	       !(EXTI->PR1 & ((1u << 5u) | (1u << 6u))));
	GPIOA->IDR &= ~(1u << 5u);
	OK(embac_exti_input_wait_for_level(&a, EMBAC_GPIO_LOW, 0u));
	GPIOA->IDR |= 1u << 5u;
	EXPECT(embac_exti_input_wait_for_level(&a, EMBAC_GPIO_LOW, 3u),
	       EMBAC_ERROR_TIMEOUT);
	OK(embac_exti_input_deinit(&a));
	assert(embac_test_irq_enabled[EXTI9_5_IRQn]);
	OK(embac_exti_input_deinit(&b));
	assert(!embac_test_irq_enabled[EXTI9_5_IRQn]);
	assert(embac_clock_users == 0u);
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
	embac_i2c_controller_t controller = {0};
	embac_i2c_controller_config_t config =
	    embac_i2c_controller_config(EMBAC_I2C1);
	config.clocks = &clocks;
	config.scl_pin = EMBAC_PIN_PB8;
	config.sda_pin = EMBAC_PIN_PB9;
	config.bus_frequency_hz = 0u;
	EXPECT(embac_i2c_controller_build(&config, &controller),
	       EMBAC_ERROR_UNSUPPORTED);
	config.bus_frequency_hz = 100000u;
	OK(embac_i2c_controller_build(&config, &controller));
	assert(controller._actual_hz > 80000u && controller._actual_hz <= 100000u);
	wire.regs = I2C1;
	wire.mode = SCRIPT_WRITE;
	wire.limit = 300u;
	wire.count = 0u;
	wire.started = false;
	wire.present = false;
	wire.reload = false;
	embac_test_poll_hook = wire_poll;
	uint8_t data[300], received[4] = {0};
	for (unsigned i = 0; i < 300u; ++i)
		data[i] = (uint8_t)i;
	size_t count;
	OK(embac_i2c_controller_write(&controller, 0x42u, data, 300u, &count,
	                               5000u));
	assert(count == 300u && memcmp(wire.data, data, 300u) == 0);
	wire.mode = SCRIPT_READ;
	wire.limit = 4u;
	wire.count = 0u;
	wire.started = false;
	wire.present = false;
	wire.reload = false;
	memcpy(wire.data, data, 4u);
	OK(embac_i2c_controller_read(&controller, 0x42u, received, 4u, &count,
	                              100u));
	assert(count == 4u && memcmp(received, data, 4u) == 0);
	wire.mode = SCRIPT_NACK;
	wire.started = false;
	EXPECT(
	    embac_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 100u),
	    EMBAC_ERROR_NACK);
	assert(count == 0u);
	wire.mode = SCRIPT_ARLO;
	EXPECT(
	    embac_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 100u),
	    EMBAC_ERROR_ARBITRATION_LOST);
	assert(!(I2C1->CR2 & I2C_CR2_STOP));
	I2C1->ISR = 0u;
	embac_test_poll_hook = NULL;
	EXPECT(
	    embac_i2c_controller_write(&controller, 0x42u, data, 1u, &count, 3u),
	    EMBAC_ERROR_TIMEOUT);
	assert(count == 0u && !(I2C1->ISR & I2C_ISR_BUSY));
	OK(embac_i2c_controller_deinit(&controller));
	config.bus_frequency_hz = 400000u;
	EXPECT(embac_i2c_controller_build(&config, &controller),
	       EMBAC_ERROR_UNSUPPORTED);
	embac_i2c_controller_with_rise_time_ns(&config, 300u);
	embac_i2c_controller_with_fall_time_ns(&config, 100u);
	OK(embac_i2c_controller_build(&config, &controller));
	assert(controller._actual_hz > 300000u && controller._actual_hz <= 400000u);
	OK(embac_i2c_controller_deinit(&controller));
	passed(
	    "I2C timing validation, >255-byte reload, read, NACK, arbitration and "
	    "timeout");
}
static void i2c_target(void) {
	embac_i2c_target_t target = {0};
#if defined(EMBAC_DEVICE_STM32G473CC)
	embac_i2c_target_config_t config = embac_i2c_target_config(EMBAC_I2C2);
	config.scl_pin = EMBAC_PIN_PA9;
	config.sda_pin = EMBAC_PIN_PA8;
	I2C_TypeDef* regs = I2C2;
#else
	embac_i2c_target_config_t config = embac_i2c_target_config(EMBAC_I2C1);
	config.scl_pin = EMBAC_PIN_PB8;
	config.sda_pin = EMBAC_PIN_PB9;
	I2C_TypeDef* regs = I2C1;
#endif
	config.clocks = &clocks;
	config.address_7bit = 0x42u;
	OK(embac_i2c_target_build(&config, &target));
	assert((regs->OAR1 >> 1u & 0x7fu) == 0x42u);
	regs->ISR = I2C_ISR_ADDR;
	embac_i2c_direction_t direction;
	OK(embac_i2c_target_wait_address(&target, &direction, 0u));
	assert(direction == EMBAC_I2C_WRITE_TO_TARGET);
	assert(regs->ISR & I2C_ISR_ADDR);
	wire.regs = regs;
	wire.mode = SCRIPT_TARGET_RX;
	wire.limit = 3u;
	wire.count = 0u;
	wire.present = false;
	wire.data[0] = 0x12u;
	wire.data[1] = 0x34u;
	wire.data[2] = 0x56u;
	embac_test_poll_hook = wire_poll;
	uint8_t data[4] = {0};
	size_t count;
	OK(embac_i2c_target_receive(&target, data, 4u, &count, 100u));
	assert(count == 3u && data[2] == 0x56u);
	regs->ISR = I2C_ISR_ADDR | I2C_ISR_DIR;
	wire.mode = SCRIPT_TARGET_TX;
	wire.limit = 2u;
	wire.count = 0u;
	wire.present = false;
	const uint8_t reply[] = {0xaau, 0xbbu, 0xccu};
	OK(embac_i2c_target_transmit(&target, reply, 3u, &count, 100u));
	assert(count == 2u && wire.data[0] == 0xaau && wire.data[1] == 0xbbu);
	regs->ISR = I2C_ISR_ADDR;
	wire.mode = SCRIPT_TARGET_RX;
	wire.limit = 3u;
	wire.count = 0u;
	wire.present = false;
	data[2] = 0xccu;
	EXPECT(embac_i2c_target_receive(&target, data, 2u, &count, 100u),
	       EMBAC_ERROR_OVERFLOW);
	assert(count == 2u && data[2] == 0xccu);
	regs->ISR = I2C_ISR_ADDR;
	embac_test_poll_hook = NULL;
	EXPECT(embac_i2c_target_receive(&target, data, 4u, &count, 3u),
	       EMBAC_ERROR_TIMEOUT);
	assert(!target._address_pending);
	OK(embac_i2c_target_deinit(&target));
	assert(embac_clock_users == 0u);
	passed(
	    "I2C target address stretching, variable-length RX/TX and timeout "
	    "recovery");
}
static void analog(void) {
	embac_dac_channel_t first = {0}, second = {0};
	embac_dac_channel_config_t config =
	    embac_dac_channel_config(EMBAC_DAC3_CH1);
#if defined(EMBAC_DEVICE_STM32G473CC)
	config.initial_value_raw = 512u;
	OK(embac_dac_channel_build(&config, &first));
	config.instance = EMBAC_DAC3_CH2;
	config.initial_value_raw = 1024u;
	OK(embac_dac_channel_build(&config, &second));
	assert((DAC3->CR & (DAC_CR_EN1 | DAC_CR_EN2)) == (DAC_CR_EN1 | DAC_CR_EN2));
	EXPECT(embac_dac_channel_write_raw(&first, 4096u, 20u),
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	embac_comparator_t comp = {0};
	embac_comparator_config_t comparison =
	    embac_comparator_config(EMBAC_COMP1);
	comparison.positive_pin = EMBAC_PIN_PA1;
	comparison.output_pin = EMBAC_PIN_PA6;
	comparison.negative_dac = &second;
	EXPECT(embac_comparator_build(&comparison, &comp),
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	comparison.negative_dac = &first;
	OK(embac_comparator_build(&comparison, &comp));
	assert((COMP1->CSR & COMP_CSR_INMSEL) == COMP_CSR_INMSEL_2);
	EXPECT(embac_dac_channel_deinit(&first), EMBAC_ERROR_RESOURCE_BUSY);
	OK(embac_dac_channel_write_raw(&first, 600u, 20u));
	assert(DAC3->DHR12R1 == 600u);
	COMP1->CSR |= COMP_CSR_VALUE;
	embac_comparator_level_t level;
	OK(embac_comparator_read(&comp, &level));
	assert(level == EMBAC_COMPARATOR_HIGH);
	OK(embac_comparator_deinit(&comp));
	OK(embac_dac_channel_deinit(&first));
	assert(DAC3->CR & DAC_CR_EN2);
	OK(embac_dac_channel_deinit(&second));
#else
	(void)second;
	EXPECT(embac_dac_channel_build(&config, &first), EMBAC_ERROR_UNSUPPORTED);
	embac_comparator_t comp = {0};
	embac_comparator_config_t comparison =
	    embac_comparator_config(EMBAC_COMP1);
	EXPECT(embac_comparator_build(&comparison, &comp),
	       EMBAC_ERROR_UNSUPPORTED);
#endif
	assert(embac_clock_users == 0u);
	passed(
	    "DAC/comparator routing, reference ownership and device capabilities");
}
static void broken_clock_switch(void) {
	RCC->CFGR &=
	    ~RCC_CFGR_SWS; /* Neither old nor requested source is acknowledged. */
}
static void unrecoverable_clock_fault(void) {
	embac_clocks_config_t config = embac_clocks_config(EMBAC_RCC);
	config.hse_crystal_hz = 32000000u;
	config.system_source = EMBAC_CLOCK_SOURCE_HSE;
	config.startup_timeout_ms = 4u;
	embac_clocks_t before = clocks;
	embac_test_poll_hook = broken_clock_switch;
	EXPECT(embac_clocks_build(&config, &clocks), EMBAC_ERROR_IO);
	assert(memcmp(&before, &clocks, sizeof(clocks)) == 0);
	EXPECT(embac_clocks_build(&config, &clocks), EMBAC_ERROR_IO);
	embac_gpio_input_t pin = {0};
	embac_gpio_input_config_t input = embac_gpio_input_config(EMBAC_PIN_PA0);
	EXPECT(embac_gpio_input_build(&input, &pin), EMBAC_ERROR_NOT_INITIALIZED);
	embac_test_poll_hook = NULL;
	passed("unrecoverable clock rollback blocks unsafe peripheral reuse");
}
int main(void) {
	embac_test_reset();
	printf("Testing %s\n", embac_device_name());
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
	assert(embac_clock_users == 0u);
	OK(embac_clocks_deinit(&clocks));
	assert(embac_active_clocks == NULL);
	embac_clocks_config_t hse = embac_clocks_config(EMBAC_RCC);
	hse.hse_crystal_hz = 32000000u;
	hse.system_source = EMBAC_CLOCK_SOURCE_HSE;
	hse.ahb_divider = 2u;
	hse.apb1_divider = 2u;
	hse.apb2_divider = 4u;
	OK(embac_clocks_build(&hse, &clocks));
	assert(embac_clocks_system_hz(&clocks) == 32000000u);
	assert(embac_clocks_ahb_hz(&clocks) == 16000000u);
	assert(embac_clocks_apb1_hz(&clocks) == 8000000u);
	assert(embac_clocks_apb2_hz(&clocks) == 4000000u);
	OK(embac_clocks_deinit(&clocks));
	passed("HSE system source and independent AHB/APB dividers");
#if defined(EMBAC_DEVICE_STM32WB35CE)
	embac_clocks_config_t fast = embac_clocks_config(EMBAC_RCC);
	fast.hse_crystal_hz = 32000000u;
	fast.system_source = EMBAC_CLOCK_SOURCE_WB_PLL64;
	OK(embac_clocks_build(&fast, &clocks));
	assert(embac_clocks_system_hz(&clocks) == 64000000u &&
	       embac_clocks_apb1_hz(&clocks) == 64000000u);
	assert((FLASH->ACR & FLASH_ACR_LATENCY) >= 3u);
	assert((RCC->EXTCFGR & RCC_EXTCFGR_C2HPRE) ==
	       (8u << RCC_EXTCFGR_C2HPRE_Pos));
	assert((RCC->PLLCFGR & RCC_PLLCFGR_PLLR) == RCC_PLLCFGR_PLLR_0);
	OK(embac_clocks_deinit(&clocks));
	assert(!(RCC->CR & RCC_CR_PLLON));
	passed("64 MHz WB PLL, safe flash latency and 32 MHz CPU2 divider");
#endif
	unrecoverable_clock_fault();
	printf("%u driver test groups passed\n", groups);
	return 0;
}
