#include "internal.h"
#define UART_ERRORS (USART_ISR_PE | USART_ISR_FE | USART_ISR_NE | USART_ISR_ORE)

static const void* reservations[2];

typedef struct {
	stmini_uart_completion_fn callback;
	void* user;
	stmini_status_t status;
	size_t count;
} notification_t;
static bool instance_valid(stmini_uart_instance_t instance) {
	return instance == STMINI_USART1 || instance == STMINI_LPUART1;
}
static bool valid(const stmini_uart_t* uart) {
	return uart && uart->_self == uart && instance_valid(uart->_instance) &&
	       stmini_uart_owners[uart->_instance->id] == uart;
}
static uint8_t read_data(USART_TypeDef* regs, uint8_t mask) {
	uint8_t value = (uint8_t)regs->RDR & mask;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~USART_ISR_RXNE;
#endif
	return value;
}
static void write_data(USART_TypeDef* regs, uint8_t value) {
	regs->TDR = value;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~(USART_ISR_TXE | USART_ISR_TC);
#endif
}
static bool baud_settings(uint32_t clock, uint32_t baud, bool low_power,
                          uint32_t* prescaler, uint32_t* brr) {
	static const uint16_t divisors[] = {1,  2,  4,  6,  8,   10,
	                                    12, 16, 32, 64, 128, 256};
	if (!baud || !clock)
		return false;
	for (unsigned i = 0; i < 12u; ++i) {
		uint64_t numerator = (uint64_t)clock * (low_power ? 256u : 1u);
		uint64_t denominator = (uint64_t)divisors[i] * baud;
		uint64_t value = (numerator + denominator / 2u) / denominator;
		if (value < (low_power ? 768u : 16u) ||
		    value > (low_power ? 0xfffffu : 0xffffu))
			continue;
		uint64_t target = value * denominator;
		uint64_t difference = numerator > target ? numerator - target
		                                         : target - numerator;
		if (difference * 100u > target * 2u)
			continue;
		*prescaler = i;
		*brr = (uint32_t)value;
		return true;
	}
	return false;
}
stmini_status_t stmini_uart_build(const stmini_uart_config_t* config,
                                  stmini_uart_t* uart) {
	if (!config || !uart || !instance_valid(config->instance) ||
	    (config->data_bits != STMINI_UART_DATA_BITS_7 &&
	     config->data_bits != STMINI_UART_DATA_BITS_8) ||
	    (unsigned)config->parity > 2u || (unsigned)config->stop_bits > 3u ||
	    (unsigned)config->flow_control > 3u || (unsigned)config->mode > 2u ||
	    config->interrupt_priority >= 16u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!stmini_clocks_valid(config->clocks))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_status_t status =
	    stmini_timeout_valid(config->initialization_timeout_ms);
	if (status != STMINI_OK)
		return status;
	const struct stmini_uart_descriptor* instance = config->instance;
	if (instance->low_power &&
	    (config->stop_bits == STMINI_UART_STOP_BITS_0_5 ||
	     config->stop_bits == STMINI_UART_STOP_BITS_1_5))
		return STMINI_ERROR_UNSUPPORTED;
	stmini_pin_t pins[4] = {config->tx_pin, config->rx_pin, STMINI_PIN_NONE,
	                        STMINI_PIN_NONE};
	uint8_t signals[4] = {ROUTE_TX, ROUTE_RX, ROUTE_RTS, ROUTE_CTS};
	unsigned count = 2u;
	if (config->flow_control & STMINI_UART_FLOW_CONTROL_RTS) {
		pins[count] = config->rts_pin;
		signals[count++] = ROUTE_RTS;
	}
	if (config->flow_control & STMINI_UART_FLOW_CONTROL_CTS) {
		pins[count] = config->cts_pin;
		signals[count++] = ROUTE_CTS;
	}
	const stmini_route_t* routes[4];
	for (unsigned i = 0; i < count; ++i) {
		routes[i] = stmini_find_route(instance->routes, instance->route_count,
		                              pins[i], signals[i]);
		if (!routes[i])
			return STMINI_ERROR_UNSUPPORTED;
		for (unsigned j = 0; j < i; ++j)
			if (pins[i] == pins[j])
				return STMINI_ERROR_INVALID_CONFIGURATION;
	}
	uint32_t clock = instance->bus == 2u
	                     ? stmini_clocks_apb2_hz(config->clocks)
	                     : stmini_clocks_apb1_hz(config->clocks);
	uint32_t prescaler, brr;
	if (!baud_settings(clock, config->baudrate, instance->low_power, &prescaler,
	                   &brr))
		return STMINI_ERROR_UNSUPPORTED;
	if (config->mode == STMINI_UART_MODE_DMA) {
		if (config->tx_dma == config->rx_dma ||
		    !stmini_dma_valid(config->tx_dma) ||
		    !stmini_dma_valid(config->rx_dma))
			return STMINI_ERROR_INVALID_CONFIGURATION;
	} else if (config->tx_dma || config->rx_dma)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	uint32_t key = stmini_lock();
	unsigned claimed = 0u;
	bool irq = false, tx_bound = false, rx_bound = false;
	if (stmini_owner_used(uart) || stmini_uart_owners[instance->id] ||
	    reservations[instance->id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	status = stmini_clock_acquire(config->clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	reservations[instance->id] = uart;
	for (; claimed < count; ++claimed) {
		status = stmini_pin_claim(pins[claimed], uart, false);
		if (status != STMINI_OK)
			goto fail;
	}
	if (config->mode != STMINI_UART_MODE_BLOCKING) {
		status = stmini_irq_acquire(instance->irq, config->interrupt_priority);
		if (status != STMINI_OK)
			goto fail;
		irq = true;
	}
	if (config->mode == STMINI_UART_MODE_DMA) {
		status = stmini_dma_bind(config->tx_dma, uart, instance->tx_request);
		if (status != STMINI_OK)
			goto fail;
		tx_bound = true;
		status = stmini_dma_bind(config->rx_dma, uart, instance->rx_request);
		if (status != STMINI_OK)
			goto fail;
		rx_bound = true;
	}
	*instance->enable |= instance->enable_mask;
	(void)*instance->enable;
	RCC->CCIPR &=
	    ~instance->kernel_mask; /* Explicitly select the matching PCLK. */
	USART_TypeDef* regs = instance->regs;
	regs->CR1 = 0u;
	regs->CR2 = (uint32_t)config->stop_bits << USART_CR2_STOP_Pos;
	regs->CR3 =
	    ((config->flow_control & STMINI_UART_FLOW_CONTROL_RTS) ? USART_CR3_RTSE
	                                                           : 0u) |
	    ((config->flow_control & STMINI_UART_FLOW_CONTROL_CTS) ? USART_CR3_CTSE
	                                                           : 0u);
	regs->PRESC = prescaler;
	regs->BRR = brr;
	for (unsigned i = 0; i < count; ++i)
		stmini_pin_mode(pins[i], 2u, false, STMINI_GPIO_PULL_NONE,
		                STMINI_GPIO_SPEED_HIGH, routes[i]->af);
	uint32_t word = 0u;
	unsigned word_bits = (unsigned)config->data_bits +
	                     (config->parity != STMINI_UART_PARITY_NONE ? 1u : 0u);
	if (word_bits == 7u)
		word = USART_CR1_M1;
	else if (word_bits == 9u)
		word = USART_CR1_M0;
	if (config->parity != STMINI_UART_PARITY_NONE)
		word |= USART_CR1_PCE;
	if (config->parity == STMINI_UART_PARITY_ODD)
		word |= USART_CR1_PS;
	stmini_clear_flags(&regs->ICR, &regs->ISR, UART_ERRORS | USART_ISR_TC);
	regs->CR1 = word | USART_CR1_RE | USART_CR1_TE | USART_CR1_UE;
	stmini_unlock(key);
	status = stmini_wait_bits(&regs->ISR, USART_ISR_REACK | USART_ISR_TEACK,
	                          USART_ISR_REACK | USART_ISR_TEACK,
	                          stmini_time_now_ms(),
	                          config->initialization_timeout_ms);
	key = stmini_lock();
	if (status != STMINI_OK) {
		regs->CR1 = 0u;
		*instance->enable &= ~instance->enable_mask;
		goto fail;
	}
	*uart = (stmini_uart_t){
	    ._self = uart,
	    ._instance = instance,
	    ._clocks = config->clocks,
	    ._pin_count = (uint8_t)count,
	    ._mode = (uint8_t)config->mode,
	    ._mask = config->data_bits == STMINI_UART_DATA_BITS_7 ? 0x7fu : 0xffu,
	    ._tx_dma = config->tx_dma,
	    ._rx_dma = config->rx_dma};
	for (unsigned i = 0; i < count; ++i)
		uart->_pins[i] = pins[i];
	reservations[instance->id] = NULL;
	stmini_uart_owners[instance->id] = uart;
	stmini_unlock(key);
	return STMINI_OK;
fail:
	reservations[instance->id] = NULL;
	if (rx_bound)
		stmini_dma_unbind(config->rx_dma, uart);
	if (tx_bound)
		stmini_dma_unbind(config->tx_dma, uart);
	if (irq)
		stmini_irq_release(instance->irq);
	while (claimed)
		stmini_pin_release(pins[--claimed], uart);
	stmini_clock_release(config->clocks);
	stmini_unlock(key);
	return status;
}
static notification_t finish_tx(stmini_uart_t* uart, stmini_status_t status) {
	uart->_instance->regs->CR1 &= ~(USART_CR1_TXEIE | USART_CR1_TCIE);
	uart->_instance->regs->CR3 &= ~USART_CR3_DMAT;
	notification_t note = {uart->_tx_complete, uart->_tx_user, status,
	                       uart->_tx_position};
	uart->_tx_active = false;
	uart->_tx_complete = NULL;
	uart->_tx_data = NULL;
	return note;
}
static notification_t finish_rx(stmini_uart_t* uart, stmini_status_t status) {
	uart->_instance->regs->CR1 &= ~(USART_CR1_RXNEIE | USART_CR1_PEIE);
	uart->_instance->regs->CR3 &= ~(USART_CR3_DMAR | USART_CR3_EIE);
	notification_t note = {uart->_rx_complete, uart->_rx_user, status,
	                       uart->_rx_position};
	uart->_rx_active = false;
	uart->_rx_complete = NULL;
	uart->_rx_data = NULL;
	return note;
}
static void deliver(stmini_uart_t* uart, notification_t note) {
	if (!note.callback)
		return;
	uint32_t key = stmini_lock();
	++uart->_callback_depth;
	stmini_unlock(key);
	note.callback(note.user, note.status, note.count);
	key = stmini_lock();
	--uart->_callback_depth;
	stmini_unlock(key);
}
static stmini_status_t uart_error(USART_TypeDef* regs) {
	if (!(regs->ISR & UART_ERRORS))
		return STMINI_OK;
	stmini_status_t status = (regs->ISR & USART_ISR_ORE) ? STMINI_ERROR_OVERFLOW
	                                                     : STMINI_ERROR_IO;
	stmini_clear_flags(&regs->ICR, &regs->ISR, UART_ERRORS);
	regs->RQR = USART_RQR_RXFRQ;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~USART_ISR_RXNE;
#endif
	return status;
}
static stmini_status_t wait_flag(USART_TypeDef* regs, uint32_t flag,
                                 bool receive, uint32_t start,
                                 uint32_t timeout_ms) {
	for (;;) {
		if (receive) {
			stmini_status_t status = uart_error(regs);
			if (status != STMINI_OK)
				return status;
		}
		if (regs->ISR & flag)
			return STMINI_OK;
		if (stmini_expired(start, timeout_ms))
			return STMINI_ERROR_TIMEOUT;
		stmini_poll();
	}
}
stmini_status_t stmini_uart_write_blocking(stmini_uart_t* uart,
                                           const uint8_t* data, size_t length,
                                           size_t* written,
                                           uint32_t timeout_ms) {
	if (!written || (!data && length))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*written = 0u;
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (uart->_mode != STMINI_UART_MODE_BLOCKING)
		return STMINI_ERROR_UNSUPPORTED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t key = stmini_lock();
	if (uart->_tx_active || uart->_aborting || uart->_callback_depth) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	uart->_tx_active = true;
	stmini_unlock(key);
	USART_TypeDef* regs = uart->_instance->regs;
	uint32_t start = stmini_time_now_ms();
	for (; *written < length; ++*written) {
		status = wait_flag(regs, USART_ISR_TXE, false, start, timeout_ms);
		if (status != STMINI_OK)
			break;
		write_data(regs, data[*written] & uart->_mask);
	}
	if (status == STMINI_OK && length)
		status = wait_flag(regs, USART_ISR_TC, false, start, timeout_ms);
	key = stmini_lock();
	uart->_tx_active = false;
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_uart_read_blocking(stmini_uart_t* uart, uint8_t* data,
                                          size_t length, size_t* received,
                                          uint32_t timeout_ms) {
	if (!received || (!data && length))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*received = 0u;
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (uart->_mode != STMINI_UART_MODE_BLOCKING)
		return STMINI_ERROR_UNSUPPORTED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t key = stmini_lock();
	if (uart->_rx_active || uart->_aborting || uart->_callback_depth) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	uart->_rx_active = true;
	stmini_unlock(key);
	USART_TypeDef* regs = uart->_instance->regs;
	uint32_t start = stmini_time_now_ms();
	for (; *received < length; ++*received) {
		status = wait_flag(regs, USART_ISR_RXNE, true, start, timeout_ms);
		if (status != STMINI_OK)
			break;
		data[*received] = read_data(regs, uart->_mask);
	}
	key = stmini_lock();
	uart->_rx_active = false;
	stmini_unlock(key);
	return status;
}
static void dma_tx_done(void* user, stmini_status_t status) {
	stmini_uart_t* uart = user;
	uint32_t key = stmini_lock();
	if (!valid(uart) || !uart->_tx_active || uart->_aborting) {
		stmini_unlock(key);
		return;
	}
	uart->_tx_position = stmini_dma_progress(uart->_tx_dma);
	uart->_instance->regs->CR3 &= ~USART_CR3_DMAT;
	if (status == STMINI_OK) {
		uart->_instance->regs->CR1 |= USART_CR1_TCIE;
		stmini_unlock(key);
		return;
	}
	notification_t note = finish_tx(uart, status);
	stmini_unlock(key);
	deliver(uart, note);
}
static void dma_rx_done(void* user, stmini_status_t status) {
	stmini_uart_t* uart = user;
	uint32_t key = stmini_lock();
	if (!valid(uart) || !uart->_rx_active || uart->_aborting) {
		stmini_unlock(key);
		return;
	}
	uart->_rx_position = stmini_dma_progress(uart->_rx_dma);
	/* DMA completion may preempt the UART error IRQ. Do not publish success
	 * before checking the error flags belonging to this same RX transfer. */
	stmini_status_t rx_status = uart_error(uart->_instance->regs);
	if (status == STMINI_OK)
		status = rx_status;
	notification_t note = finish_rx(uart, status);
	stmini_unlock(key);
	deliver(uart, note);
}
stmini_status_t stmini_uart_write_async(stmini_uart_t* uart,
                                        const uint8_t* data, size_t length,
                                        stmini_uart_completion_fn complete,
                                        void* user) {
	if (!data || !length || !complete)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (uart->_mode == STMINI_UART_MODE_BLOCKING)
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (uart->_tx_active || uart->_aborting || uart->_callback_depth) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	uart->_tx_data = data;
	uart->_tx_length = length;
	uart->_tx_position = 0u;
	uart->_tx_complete = complete;
	uart->_tx_user = user;
	uart->_tx_active = true;
	USART_TypeDef* regs = uart->_instance->regs;
	stmini_clear_flags(&regs->ICR, &regs->ISR, USART_ISR_TC);
	if (uart->_mode == STMINI_UART_MODE_DMA) {
		stmini_status_t status = stmini_dma_start(
		    uart->_tx_dma, true, &regs->TDR, (void*)(uintptr_t)data, length,
		    dma_tx_done, uart);
		if (status != STMINI_OK) {
			uart->_tx_active = false;
			uart->_tx_data = NULL;
			uart->_tx_complete = NULL;
			stmini_unlock(key);
			return status;
		}
		regs->CR3 |= USART_CR3_DMAT;
	} else
		regs->CR1 |= USART_CR1_TXEIE;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_uart_read_async(stmini_uart_t* uart, uint8_t* data,
                                       size_t length,
                                       stmini_uart_completion_fn complete,
                                       void* user) {
	if (!data || !length || !complete)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	if (uart->_mode == STMINI_UART_MODE_BLOCKING)
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (uart->_rx_active || uart->_aborting || uart->_callback_depth) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = uart_error(uart->_instance->regs);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	uart->_rx_data = data;
	uart->_rx_length = length;
	uart->_rx_position = 0u;
	uart->_rx_complete = complete;
	uart->_rx_user = user;
	uart->_rx_active = true;
	USART_TypeDef* regs = uart->_instance->regs;
	if (uart->_mode == STMINI_UART_MODE_DMA) {
		status = stmini_dma_start(uart->_rx_dma, false, &regs->RDR, data,
		                          length, dma_rx_done, uart);
		if (status != STMINI_OK) {
			uart->_rx_active = false;
			uart->_rx_data = NULL;
			uart->_rx_complete = NULL;
			stmini_unlock(key);
			return status;
		}
		regs->CR3 |= USART_CR3_DMAR;
	} else
		regs->CR1 |= USART_CR1_RXNEIE;
	regs->CR1 |= USART_CR1_PEIE;
	regs->CR3 |= USART_CR3_EIE;
	stmini_unlock(key);
	return STMINI_OK;
}
void stmini_uart_on_irq(stmini_uart_t* uart) {
	if (!valid(uart))
		return;
	uint32_t key = stmini_lock();
	if (uart->_aborting || uart->_mode == STMINI_UART_MODE_BLOCKING) {
		stmini_unlock(key);
		return;
	}
	USART_TypeDef* regs = uart->_instance->regs;
	notification_t tx = {0}, rx = {0};
	uint32_t flags = regs->ISR;
	if (uart->_rx_active && (flags & UART_ERRORS)) {
		stmini_status_t status = uart_error(regs);
		if (uart->_mode == STMINI_UART_MODE_DMA) {
			regs->CR3 &= ~USART_CR3_DMAR;
			uart->_rx_dma->_instance->regs->CCR &= ~DMA_CCR_EN;
			if (uart->_rx_dma->_instance->regs->CCR & DMA_CCR_EN) {
				regs->CR1 &= ~USART_CR1_PEIE;
				regs->CR3 &= ~USART_CR3_EIE;
				stmini_unlock(key);
				return; /* Foreground abort must recover. */
			}
			uart->_rx_dma->_active = false;
#ifndef STMINI_HOST_TEST
			__DMB();
#endif
			uart->_rx_position = stmini_dma_progress(uart->_rx_dma);
			stmini_clear_flags(&uart->_rx_dma->_instance->controller->IFCR,
			                   &uart->_rx_dma->_instance->controller->ISR,
			                   15u << uart->_rx_dma->_instance->shift);
		}
		rx = finish_rx(uart, status);
	} else if (uart->_rx_active && uart->_mode == STMINI_UART_MODE_INTERRUPT &&
	           (flags & USART_ISR_RXNE)) {
		uart->_rx_data[uart->_rx_position++] = read_data(regs, uart->_mask);
		if (uart->_rx_position == uart->_rx_length)
			rx = finish_rx(uart, STMINI_OK);
	}
	if (uart->_tx_active && (regs->CR1 & USART_CR1_TXEIE) &&
	    (flags & USART_ISR_TXE)) {
		write_data(regs, uart->_tx_data[uart->_tx_position++] & uart->_mask);
		if (uart->_tx_position == uart->_tx_length) {
			regs->CR1 = (regs->CR1 & ~USART_CR1_TXEIE) | USART_CR1_TCIE;
		}
	}
	/* Re-read after TDR writes: the old snapshot may have had TC set. */
	if (uart->_tx_active && (regs->CR1 & USART_CR1_TCIE) &&
	    (regs->ISR & USART_ISR_TC)) {
		stmini_clear_flags(&regs->ICR, &regs->ISR, USART_ISR_TC);
		tx = finish_tx(uart, STMINI_OK);
	}
	stmini_unlock(key);
	deliver(uart, rx);
	deliver(uart, tx);
}
stmini_status_t stmini_uart_abort(stmini_uart_t* uart, uint32_t timeout_ms) {
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t key = stmini_lock();
	if (uart->_callback_depth) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	uart->_aborting = true;
	USART_TypeDef* regs = uart->_instance->regs;
	regs->CR1 &= ~(USART_CR1_TXEIE | USART_CR1_TCIE | USART_CR1_RXNEIE |
	               USART_CR1_PEIE);
	regs->CR3 &= ~(USART_CR3_DMAT | USART_CR3_DMAR | USART_CR3_EIE);
	if (uart->_mode == STMINI_UART_MODE_DMA) {
		uart->_tx_dma->_instance->regs->CCR &= ~(DMA_CCR_TCIE | DMA_CCR_TEIE |
		                                         DMA_CCR_HTIE);
		uart->_rx_dma->_instance->regs->CCR &= ~(DMA_CCR_TCIE | DMA_CCR_TEIE |
		                                         DMA_CCR_HTIE);
	}
	stmini_unlock(key);
	uint32_t start = stmini_time_now_ms();
	if (uart->_mode == STMINI_UART_MODE_DMA) {
		status = stmini_dma_stop(uart->_tx_dma, start, timeout_ms);
		if (status != STMINI_OK)
			return status;
		status = stmini_dma_stop(uart->_rx_dma, start, timeout_ms);
		if (status != STMINI_OK)
			return status;
	}
	regs->CR1 &= ~(USART_CR1_TE | USART_CR1_RE);
	status = stmini_wait_bits(&regs->ISR, USART_ISR_TEACK | USART_ISR_REACK, 0u,
	                          start, timeout_ms);
	if (status != STMINI_OK)
		return status;
	regs->RQR = USART_RQR_RXFRQ | USART_RQR_TXFRQ;
	stmini_clear_flags(&regs->ICR, &regs->ISR, UART_ERRORS | USART_ISR_TC);
	regs->CR1 |= USART_CR1_TE | USART_CR1_RE;
	status = stmini_wait_bits(&regs->ISR, USART_ISR_TEACK | USART_ISR_REACK,
	                          USART_ISR_TEACK | USART_ISR_REACK, start,
	                          timeout_ms);
	if (status != STMINI_OK)
		return status;
	key = stmini_lock();
	notification_t tx = {0}, rx = {0};
	if (uart->_tx_active) {
		if (uart->_mode == STMINI_UART_MODE_DMA)
			uart->_tx_position = stmini_dma_progress(uart->_tx_dma);
		tx = finish_tx(uart, STMINI_ERROR_CANCELLED);
	}
	if (uart->_rx_active) {
		if (uart->_mode == STMINI_UART_MODE_DMA)
			uart->_rx_position = stmini_dma_progress(uart->_rx_dma);
		rx = finish_rx(uart, STMINI_ERROR_CANCELLED);
	}
	stmini_unlock(key);
	deliver(uart, rx);
	deliver(uart, tx);
	key = stmini_lock();
	uart->_aborting = false;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_uart_deinit(stmini_uart_t* uart) {
	if (!valid(uart))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (uart->_tx_active || uart->_rx_active || uart->_callback_depth ||
	    uart->_aborting) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	uart->_instance->regs->CR1 = 0u;
	uart->_instance->regs->CR3 = 0u;
	if (uart->_mode != STMINI_UART_MODE_BLOCKING)
		stmini_irq_release(uart->_instance->irq);
	if (uart->_mode == STMINI_UART_MODE_DMA) {
		stmini_dma_unbind(uart->_tx_dma, uart);
		stmini_dma_unbind(uart->_rx_dma, uart);
	}
	*uart->_instance->enable &= ~uart->_instance->enable_mask;
	for (unsigned i = 0; i < uart->_pin_count; ++i)
		stmini_pin_release(uart->_pins[i], uart);
	stmini_uart_owners[uart->_instance->id] = NULL;
	stmini_clock_release(uart->_clocks);
	uart->_self = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
