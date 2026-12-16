#include "internal.h"

static bool valid(const embac_uart_t* uart) {
	return uart && uart->_self == uart && uart->_instance &&
	       uart->_instance->id < EMBAC_NRF_UART_COUNT &&
	       embac_nrf_uart_owners[uart->_instance->id] == uart;
}

static bool instance_valid(embac_uart_instance_t instance) {
	for (unsigned i = 0; i < EMBAC_NRF_UART_COUNT; ++i)
		if (embac_nrf_uarts[i] == instance)
			return true;
	return false;
}

static bool pin_in_domain(embac_uart_instance_t instance, embac_pin_t pin) {
	return embac_device_pin_available(pin) &&
	       (instance->port_mask & (1u << EMBAC_PIN_PORT(pin))) != 0u;
}

static uint32_t baudrate_reg(uint32_t baudrate) {
	switch (baudrate) {
		case 9600u:
			return 0x00275000u;
		case 19200u:
			return 0x004EA000u;
		case 38400u:
			return 0x009D5000u;
		case 57600u:
			return 0x00EB0000u;
		case 115200u:
			return 0x01D60000u;
		case 230400u:
			return 0x03B00000u;
		case 460800u:
			return 0x07400000u;
		case 921600u:
			return 0x0F000000u;
		case 1000000u:
			return 0x10000000u;
		default:
			return 0u;
	}
}

embac_status_t embac_uart_build(const embac_uart_config_t* config,
                                embac_uart_t* uart) {
	if (!config || !uart || !instance_valid(config->instance) ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    config->data_bits != EMBAC_UART_DATA_BITS_8 ||
	    (unsigned)config->parity > 2u ||
	    (config->stop_bits != EMBAC_UART_STOP_BITS_1 &&
	     config->stop_bits != EMBAC_UART_STOP_BITS_2) ||
	    (unsigned)config->flow_control > 3u || (unsigned)config->mode > 2u ||
	    config->interrupt_priority >= 8u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	/* nRF54L UARTE uses built-in EasyDMA; external DMA handles are unsupported.
	 */
	if (config->tx_dma || config->rx_dma)
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t br = baudrate_reg(config->baudrate);
	if (!br)
		return EMBAC_ERROR_UNSUPPORTED;
	bool need_rts = config->flow_control == EMBAC_UART_FLOW_CONTROL_RTS ||
	                config->flow_control == EMBAC_UART_FLOW_CONTROL_RTS_CTS;
	bool need_cts = config->flow_control == EMBAC_UART_FLOW_CONTROL_CTS ||
	                config->flow_control == EMBAC_UART_FLOW_CONTROL_RTS_CTS;
	if ((config->tx_pin == EMBAC_PIN_NONE &&
	     config->rx_pin == EMBAC_PIN_NONE) ||
	    (need_rts && config->rts_pin == EMBAC_PIN_NONE) ||
	    (need_cts && config->cts_pin == EMBAC_PIN_NONE) ||
	    (!need_rts && config->rts_pin != EMBAC_PIN_NONE) ||
	    (!need_cts && config->cts_pin != EMBAC_PIN_NONE))
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	embac_pin_t pins[4] = {config->tx_pin, config->rx_pin, config->rts_pin,
	                       config->cts_pin};
	for (unsigned i = 0; i < 4u; ++i) {
		if (pins[i] == EMBAC_PIN_NONE)
			continue;
		if (!pin_in_domain(config->instance, pins[i]))
			return EMBAC_ERROR_INVALID_CONFIGURATION;
		for (unsigned j = i + 1u; j < 4u; ++j)
			if (pins[j] == pins[i])
				return EMBAC_ERROR_INVALID_CONFIGURATION;
	}

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(uart) ||
	    embac_nrf_uart_owners[config->instance->id] != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status = embac_nrf_slot_claim(config->instance->slot, uart);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_clock_acquire(config->clocks);
	if (status != EMBAC_OK)
		goto fail_slot;

	embac_pin_t claimed[4];
	uint8_t claimed_count = 0u;
	for (unsigned i = 0; i < 4u; ++i) {
		if (pins[i] == EMBAC_PIN_NONE)
			continue;
		status = embac_nrf_pin_claim(pins[i], uart, false);
		if (status != EMBAC_OK)
			goto fail_pins;
		claimed[claimed_count++] = pins[i];
	}

	if (config->mode != EMBAC_UART_MODE_BLOCKING) {
		status = embac_nrf_irq_acquire(config->instance->irq,
		                               config->interrupt_priority);
		if (status != EMBAC_OK)
			goto fail_pins;
	}

	NRF_UARTE_Type* regs = config->instance->regs;
	regs->ENABLE = UARTE_ENABLE_ENABLE_Disabled;
	regs->INTENCLR = 0xffffffffu;
	regs->ERRORSRC = 0xfu;
	regs->PSEL.TXD = config->tx_pin != EMBAC_PIN_NONE
	                     ? embac_nrf_pin_psel(config->tx_pin)
	                     : EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.RXD = config->rx_pin != EMBAC_PIN_NONE
	                     ? embac_nrf_pin_psel(config->rx_pin)
	                     : EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.RTS = need_rts ? embac_nrf_pin_psel(config->rts_pin)
	                          : EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.CTS = need_cts ? embac_nrf_pin_psel(config->cts_pin)
	                          : EMBAC_NRF_PSEL_DISCONNECTED;
	uint32_t out_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Output, GPIO_PIN_CNF_INPUT_Disconnect,
	    GPIO_PIN_CNF_PULL_Disabled, GPIO_PIN_CNF_DRIVE0_S0,
	    GPIO_PIN_CNF_DRIVE1_S1);
	uint32_t in_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Input, GPIO_PIN_CNF_INPUT_Connect,
	    GPIO_PIN_CNF_PULL_Disabled, GPIO_PIN_CNF_DRIVE0_S0,
	    GPIO_PIN_CNF_DRIVE1_S1);
	if (config->tx_pin != EMBAC_PIN_NONE) {
		embac_nrf_pin_write(config->tx_pin, true);
		embac_nrf_pin_config(config->tx_pin, out_cnf);
	}
	if (config->rx_pin != EMBAC_PIN_NONE)
		embac_nrf_pin_config(config->rx_pin, in_cnf);
	if (need_rts) {
		embac_nrf_pin_write(config->rts_pin, true);
		embac_nrf_pin_config(config->rts_pin, out_cnf);
	}
	if (need_cts)
		embac_nrf_pin_config(config->cts_pin, in_cnf);

	uint32_t ucfg =
	    (UARTE_CONFIG_FRAMESIZE_8bit << UARTE_CONFIG_FRAMESIZE_Pos);
	if (need_rts || need_cts)
		ucfg |= UARTE_CONFIG_HWFC_Msk;
	if (config->parity == EMBAC_UART_PARITY_EVEN)
		ucfg |= (UARTE_CONFIG_PARITY_Included << UARTE_CONFIG_PARITY_Pos);
	else if (config->parity == EMBAC_UART_PARITY_ODD)
		ucfg |= (UARTE_CONFIG_PARITY_Included << UARTE_CONFIG_PARITY_Pos) |
		        (UARTE_CONFIG_PARITYTYPE_Odd << UARTE_CONFIG_PARITYTYPE_Pos);
	if (config->stop_bits == EMBAC_UART_STOP_BITS_2)
		ucfg |= (UARTE_CONFIG_STOP_Two << UARTE_CONFIG_STOP_Pos);
	regs->BAUDRATE = br;
	regs->CONFIG = ucfg;
	regs->ENABLE = UARTE_ENABLE_ENABLE_Enabled;

	*uart = (embac_uart_t){._self = uart,
	                       ._instance = config->instance,
	                       ._clocks = config->clocks,
	                       ._pin_count = claimed_count,
	                       ._mode = (uint8_t)config->mode,
	                       ._mask = 0xffu};
	for (uint8_t i = 0; i < claimed_count; ++i)
		uart->_pins[i] = claimed[i];
	embac_nrf_uart_owners[config->instance->id] = uart;
	embac_nrf_unlock(key);
	return EMBAC_OK;

fail_pins:
	for (uint8_t i = 0; i < claimed_count; ++i)
		embac_nrf_pin_release(claimed[i], uart);
	embac_nrf_clock_release(config->clocks);
fail_slot:
	embac_nrf_slot_release(config->instance->slot, uart);
	embac_nrf_unlock(key);
	return status;
}

embac_status_t embac_uart_write_blocking(embac_uart_t* uart,
                                         const uint8_t* data, size_t length,
                                         size_t* written, uint32_t timeout_ms) {
	if (written)
		*written = 0u;
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (uart->_mode != EMBAC_UART_MODE_BLOCKING)
		return EMBAC_ERROR_UNSUPPORTED;
	if (uart->_tx_active || uart->_callback_depth)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (length && (!data || !embac_device_dma_memory(data, length) ||
	               length > 65535u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	if (!length)
		return EMBAC_OK;

	NRF_UARTE_Type* regs = uart->_instance->regs;
	if (regs->PSEL.TXD == EMBAC_NRF_PSEL_DISCONNECTED)
		return EMBAC_ERROR_UNSUPPORTED;
	uart->_tx_active = true;
	regs->EVENTS_DMA.TX.END = 0u;
	regs->EVENTS_TXSTOPPED = 0u;
	regs->DMA.TX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.TX.MAXCNT = (uint32_t)length;
	regs->TASKS_DMA.TX.START = 1u;

	uint32_t start = embac_time_now_ms();
	status = embac_nrf_wait_nonzero(&regs->EVENTS_DMA.TX.END, start,
	                                timeout_ms);
	if (status != EMBAC_OK) {
		regs->TASKS_DMA.TX.STOP = 1u;
		(void)embac_nrf_wait_nonzero(&regs->EVENTS_TXSTOPPED,
		                             embac_time_now_ms(), 10u);
	}
	if (written)
		*written = regs->DMA.TX.AMOUNT;
	uart->_tx_active = false;
	return status;
}

embac_status_t embac_uart_read_blocking(embac_uart_t* uart, uint8_t* data,
                                        size_t length, size_t* received,
                                        uint32_t timeout_ms) {
	if (received)
		*received = 0u;
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (uart->_mode != EMBAC_UART_MODE_BLOCKING)
		return EMBAC_ERROR_UNSUPPORTED;
	if (uart->_rx_active || uart->_callback_depth)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (length && (!data || !embac_device_dma_memory(data, length) ||
	               length > 65535u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	if (!length)
		return EMBAC_OK;

	NRF_UARTE_Type* regs = uart->_instance->regs;
	if (regs->PSEL.RXD == EMBAC_NRF_PSEL_DISCONNECTED)
		return EMBAC_ERROR_UNSUPPORTED;
	uart->_rx_active = true;
	regs->EVENTS_DMA.RX.END = 0u;
	regs->EVENTS_ERROR = 0u;
	regs->EVENTS_RXTO = 0u;
	regs->ERRORSRC = 0xfu;
	regs->DMA.RX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.RX.MAXCNT = (uint32_t)length;
	regs->TASKS_DMA.RX.START = 1u;

	uint32_t start = embac_time_now_ms();
	for (;;) {
		if (regs->EVENTS_ERROR) {
			uint32_t err = regs->ERRORSRC;
			regs->ERRORSRC = err;
			regs->EVENTS_ERROR = 0u;
			regs->TASKS_DMA.RX.STOP = 1u;
			status = (err & UARTE_ERRORSRC_OVERRUN_Msk) ? EMBAC_ERROR_OVERFLOW
			                                            : EMBAC_ERROR_IO;
			break;
		}
		if (regs->EVENTS_DMA.RX.END) {
			status = EMBAC_OK;
			break;
		}
		if (embac_nrf_expired(start, timeout_ms)) {
			regs->TASKS_DMA.RX.STOP = 1u;
			status = EMBAC_ERROR_TIMEOUT;
			break;
		}
		embac_nrf_poll();
	}
	if (received)
		*received = regs->DMA.RX.AMOUNT;
	uart->_rx_active = false;
	return status;
}

embac_status_t embac_uart_write_async(embac_uart_t* uart, const uint8_t* data,
                                      size_t length,
                                      embac_uart_completion_fn complete,
                                      void* user) {
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (uart->_mode == EMBAC_UART_MODE_BLOCKING)
		return EMBAC_ERROR_UNSUPPORTED;
	if (!complete || !length || !data ||
	    !embac_device_dma_memory(data, length) || length > 65535u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	NRF_UARTE_Type* regs = uart->_instance->regs;
	if (regs->PSEL.TXD == EMBAC_NRF_PSEL_DISCONNECTED)
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t key = embac_nrf_lock();
	if (uart->_tx_active || uart->_aborting || uart->_callback_depth) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	uart->_tx_data = data;
	uart->_tx_length = length;
	uart->_tx_position = 0u;
	uart->_tx_complete = complete;
	uart->_tx_user = user;
	uart->_tx_active = true;
	regs->EVENTS_DMA.TX.END = 0u;
	(void)regs->EVENTS_DMA.TX.END;
	regs->DMA.TX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.TX.MAXCNT = (uint32_t)length;
	regs->INTENSET = UARTE_INTENSET_DMATXEND_Msk;
	regs->TASKS_DMA.TX.START = 1u;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_uart_read_async(embac_uart_t* uart, uint8_t* data,
                                     size_t length,
                                     embac_uart_completion_fn complete,
                                     void* user) {
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (uart->_mode == EMBAC_UART_MODE_BLOCKING)
		return EMBAC_ERROR_UNSUPPORTED;
	if (!complete || !length || !data ||
	    !embac_device_dma_memory(data, length) || length > 65535u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	NRF_UARTE_Type* regs = uart->_instance->regs;
	if (regs->PSEL.RXD == EMBAC_NRF_PSEL_DISCONNECTED)
		return EMBAC_ERROR_UNSUPPORTED;
	uint32_t key = embac_nrf_lock();
	if (uart->_rx_active || uart->_aborting || uart->_callback_depth) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	uart->_rx_data = data;
	uart->_rx_length = length;
	uart->_rx_position = 0u;
	uart->_rx_complete = complete;
	uart->_rx_user = user;
	uart->_rx_active = true;
	regs->EVENTS_DMA.RX.END = 0u;
	regs->EVENTS_ERROR = 0u;
	(void)regs->EVENTS_DMA.RX.END;
	regs->ERRORSRC = 0xfu;
	regs->DMA.RX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.RX.MAXCNT = (uint32_t)length;
	regs->INTENSET = UARTE_INTENSET_DMARXEND_Msk | UARTE_INTENSET_ERROR_Msk;
	regs->TASKS_DMA.RX.START = 1u;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_uart_abort(embac_uart_t* uart, uint32_t timeout_ms) {
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (uart->_callback_depth)
		return EMBAC_ERROR_RESOURCE_BUSY;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	NRF_UARTE_Type* regs = uart->_instance->regs;
	uint32_t key = embac_nrf_lock();
	uart->_aborting = true;
	regs->INTENCLR = UARTE_INTENCLR_DMATXEND_Msk |
	                 UARTE_INTENCLR_DMARXEND_Msk | UARTE_INTENCLR_ERROR_Msk;
	bool had_tx = uart->_tx_active, had_rx = uart->_rx_active;
	embac_uart_completion_fn tx_cb = uart->_tx_complete,
	                         rx_cb = uart->_rx_complete;
	void *tx_user = uart->_tx_user, *rx_user = uart->_rx_user;
	if (had_tx) {
		regs->EVENTS_TXSTOPPED = 0u;
		(void)regs->EVENTS_TXSTOPPED;
		regs->TASKS_DMA.TX.STOP = 1u;
	}
	if (had_rx) {
		regs->EVENTS_RXTO = 0u;
		(void)regs->EVENTS_RXTO;
		regs->TASKS_DMA.RX.STOP = 1u;
	}
	embac_nrf_unlock(key);

#ifndef EMBAC_HOST_TEST
	uint32_t start = embac_time_now_ms();
	if (had_tx)
		(void)embac_nrf_wait_nonzero(&regs->EVENTS_TXSTOPPED, start,
		                             timeout_ms);
	if (had_rx) {
		if (embac_nrf_wait_nonzero(&regs->EVENTS_RXTO, start, timeout_ms) ==
		    EMBAC_OK) {
			regs->EVENTS_DMA.RX.END = 0u;
			(void)regs->EVENTS_DMA.RX.END;
			regs->TASKS_FLUSHRX = 1u;
			(void)embac_nrf_wait_nonzero(&regs->EVENTS_DMA.RX.END, start,
			                             timeout_ms);
		}
	}
#endif

	key = embac_nrf_lock();
	size_t tx_done = had_tx ? regs->DMA.TX.AMOUNT : 0u;
	size_t rx_done = had_rx ? regs->DMA.RX.AMOUNT : 0u;
	regs->EVENTS_DMA.TX.END = 0u;
	regs->EVENTS_DMA.RX.END = 0u;
	(void)regs->EVENTS_DMA.RX.END;
	uart->_tx_active = false;
	uart->_rx_active = false;
	uart->_tx_complete = NULL;
	uart->_rx_complete = NULL;
	uart->_aborting = false;
	++uart->_callback_depth;
	embac_nrf_unlock(key);
	if (had_tx && tx_cb)
		tx_cb(tx_user, EMBAC_ERROR_CANCELLED, tx_done);
	if (had_rx && rx_cb)
		rx_cb(rx_user, EMBAC_ERROR_CANCELLED, rx_done);
	key = embac_nrf_lock();
	--uart->_callback_depth;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

void embac_uart_on_irq(embac_uart_t* uart) {
	if (!valid(uart))
		return;
	NRF_UARTE_Type* regs = uart->_instance->regs;
	uint32_t key = embac_nrf_lock();
	embac_uart_completion_fn tx_cb = NULL, rx_cb = NULL;
	void *tx_user = NULL, *rx_user = NULL;
	size_t tx_done = 0u, rx_done = 0u;
	embac_status_t rx_status = EMBAC_OK;

	if (uart->_tx_active && regs->EVENTS_DMA.TX.END) {
		regs->EVENTS_DMA.TX.END = 0u;
		(void)regs->EVENTS_DMA.TX.END;
		regs->INTENCLR = UARTE_INTENCLR_DMATXEND_Msk;
		tx_done = regs->DMA.TX.AMOUNT;
		tx_cb = uart->_tx_complete;
		tx_user = uart->_tx_user;
		uart->_tx_active = false;
		uart->_tx_complete = NULL;
	}
	if (uart->_rx_active && (regs->EVENTS_ERROR || regs->EVENTS_DMA.RX.END)) {
		uint32_t err = regs->ERRORSRC;
		if (regs->EVENTS_ERROR) {
			regs->ERRORSRC = err;
			regs->EVENTS_ERROR = 0u;
			(void)regs->EVENTS_ERROR;
			regs->TASKS_DMA.RX.STOP = 1u;
			rx_status = (err & UARTE_ERRORSRC_OVERRUN_Msk)
			                ? EMBAC_ERROR_OVERFLOW
			                : EMBAC_ERROR_IO;
		}
		regs->EVENTS_DMA.RX.END = 0u;
		(void)regs->EVENTS_DMA.RX.END;
		regs->INTENCLR = UARTE_INTENCLR_DMARXEND_Msk | UARTE_INTENCLR_ERROR_Msk;
		rx_done = regs->DMA.RX.AMOUNT;
		rx_cb = uart->_rx_complete;
		rx_user = uart->_rx_user;
		uart->_rx_active = false;
		uart->_rx_complete = NULL;
	}
	if (tx_cb || rx_cb)
		++uart->_callback_depth;
	embac_nrf_unlock(key);

	if (tx_cb)
		tx_cb(tx_user, EMBAC_OK, tx_done);
	if (rx_cb)
		rx_cb(rx_user, rx_status, rx_done);

	if (tx_cb || rx_cb) {
		key = embac_nrf_lock();
		--uart->_callback_depth;
		embac_nrf_unlock(key);
	}
}

embac_status_t embac_uart_deinit(embac_uart_t* uart) {
	if (!valid(uart))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	if (uart->_tx_active || uart->_rx_active || uart->_callback_depth ||
	    uart->_aborting) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	NRF_UARTE_Type* regs = uart->_instance->regs;
	regs->INTENCLR = 0xffffffffu;
	regs->ENABLE = UARTE_ENABLE_ENABLE_Disabled;
	regs->PSEL.TXD = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.RXD = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.RTS = EMBAC_NRF_PSEL_DISCONNECTED;
	regs->PSEL.CTS = EMBAC_NRF_PSEL_DISCONNECTED;
	if (uart->_mode != EMBAC_UART_MODE_BLOCKING)
		embac_nrf_irq_release(uart->_instance->irq);
	embac_nrf_uart_owners[uart->_instance->id] = NULL;
	embac_nrf_slot_release(uart->_instance->slot, uart);
	for (uint8_t i = 0; i < uart->_pin_count; ++i)
		embac_nrf_pin_release(uart->_pins[i], uart);
	embac_nrf_clock_release(uart->_clocks);
	uart->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}
