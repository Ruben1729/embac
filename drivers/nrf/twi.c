#include "internal.h"

static bool valid(const embac_i2c_t* driver, uint8_t role) {
	return driver && driver->_self == driver && driver->_role == role &&
	       driver->_instance && driver->_instance->id < EMBAC_NRF_I2C_COUNT &&
	       embac_nrf_i2c_owners[driver->_instance->id] == driver;
}

static bool instance_valid(embac_i2c_instance_t instance) {
	for (unsigned i = 0; i < EMBAC_NRF_I2C_COUNT; ++i)
		if (embac_nrf_i2cs[i] == instance)
			return true;
	return false;
}

static uint32_t frequency_reg(uint32_t hz, uint32_t* actual_hz) {
	if (hz >= 1000000u) {
		*actual_hz = 1000000u;
		return TWIM_FREQUENCY_FREQUENCY_K1000;
	}
	if (hz >= 400000u) {
		*actual_hz = 400000u;
		return TWIM_FREQUENCY_FREQUENCY_K400;
	}
	if (hz >= 250000u) {
		*actual_hz = 250000u;
		return TWIM_FREQUENCY_FREQUENCY_K250;
	}
	if (hz >= 100000u) {
		*actual_hz = 100000u;
		return TWIM_FREQUENCY_FREQUENCY_K100;
	}
	return 0u;
}

static embac_status_t build(const embac_i2c_config_t* config,
                            embac_i2c_t* driver, uint8_t role) {
	if (!config || !driver || !instance_valid(config->instance) ||
	    !embac_nrf_clocks_valid(config->clocks) ||
	    config->scl_pin == EMBAC_PIN_NONE ||
	    config->sda_pin == EMBAC_PIN_NONE ||
	    config->scl_pin == config->sda_pin ||
	    !embac_device_pin_available(config->scl_pin) ||
	    !embac_device_pin_available(config->sda_pin) ||
	    !(config->instance->port_mask & (1u << EMBAC_PIN_PORT(config->scl_pin))) ||
	    !(config->instance->port_mask & (1u << EMBAC_PIN_PORT(config->sda_pin))))
		return EMBAC_ERROR_INVALID_CONFIGURATION;

	uint32_t freq_reg = 0u, actual_hz = 0u;
	if (role == 1u) {
		freq_reg = frequency_reg(config->bus_frequency_hz, &actual_hz);
		if (!freq_reg)
			return EMBAC_ERROR_INVALID_CONFIGURATION;
	} else {
		if (config->address_7bit < 0x08u || config->address_7bit > 0x77u)
			return EMBAC_ERROR_INVALID_CONFIGURATION;
	}

	uint32_t key = embac_nrf_lock();
	if (embac_nrf_owner_used(driver) ||
	    embac_nrf_i2c_owners[config->instance->id] != NULL) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status =
	    embac_nrf_slot_claim(config->instance->slot, driver);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	status = embac_nrf_clock_acquire(config->clocks);
	if (status != EMBAC_OK)
		goto fail_slot;
	status = embac_nrf_pin_claim(config->scl_pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_clock;
	status = embac_nrf_pin_claim(config->sda_pin, driver, false);
	if (status != EMBAC_OK)
		goto fail_scl;

	uint32_t pin_cnf = embac_nrf_pin_cnf(
	    GPIO_PIN_CNF_DIR_Input, GPIO_PIN_CNF_INPUT_Connect,
	    config->internal_pullups ? GPIO_PIN_CNF_PULL_Pullup
	                             : GPIO_PIN_CNF_PULL_Disabled,
	    GPIO_PIN_CNF_DRIVE0_S0, GPIO_PIN_CNF_DRIVE1_D1);
	embac_nrf_pin_config(config->scl_pin, pin_cnf);
	embac_nrf_pin_config(config->sda_pin, pin_cnf);

	if (role == 1u) {
		NRF_TWIM_Type* twim = config->instance->twim;
		twim->ENABLE = TWIM_ENABLE_ENABLE_Disabled;
		twim->INTENCLR = 0xffffffffu;
		twim->ERRORSRC = TWIM_ERRORSRC_OVERRUN_Msk |
		                 TWIM_ERRORSRC_ANACK_Msk | TWIM_ERRORSRC_DNACK_Msk;
		twim->PSEL.SCL = embac_nrf_pin_psel(config->scl_pin);
		twim->PSEL.SDA = embac_nrf_pin_psel(config->sda_pin);
		twim->FREQUENCY = freq_reg;
		twim->ENABLE = TWIM_ENABLE_ENABLE_Enabled;
	} else {
		NRF_TWIS_Type* twis = config->instance->twis;
		twis->ENABLE = TWIS_ENABLE_ENABLE_Disabled;
		twis->INTENCLR = 0xffffffffu;
		twis->ERRORSRC = TWIS_ERRORSRC_OVERFLOW_Msk |
		                 TWIS_ERRORSRC_DNACK_Msk | TWIS_ERRORSRC_OVERREAD_Msk;
		twis->PSEL.SCL = embac_nrf_pin_psel(config->scl_pin);
		twis->PSEL.SDA = embac_nrf_pin_psel(config->sda_pin);
		twis->ADDRESS[0] = config->address_7bit;
		twis->CONFIG =
		    (TWIS_CONFIG_ADDRESS0_Enabled << TWIS_CONFIG_ADDRESS0_Pos);
		twis->ORC = 0xffu;
		twis->ENABLE = TWIS_ENABLE_ENABLE_Enabled;
	}

	*driver = (embac_i2c_t){._self = driver,
	                        ._instance = config->instance,
	                        ._clocks = config->clocks,
	                        ._scl = config->scl_pin,
	                        ._sda = config->sda_pin,
	                        ._actual_hz = actual_hz,
	                        ._role = role};
	embac_nrf_i2c_owners[config->instance->id] = driver;
	embac_nrf_unlock(key);
	return EMBAC_OK;

fail_scl:
	embac_nrf_pin_release(config->scl_pin, driver);
fail_clock:
	embac_nrf_clock_release(config->clocks);
fail_slot:
	embac_nrf_slot_release(config->instance->slot, driver);
	embac_nrf_unlock(key);
	return status;
}

static embac_status_t deinit(embac_i2c_t* driver, uint8_t role) {
	if (!valid(driver, role))
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	if (driver->_busy) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	if (role == 1u) {
		NRF_TWIM_Type* twim = driver->_instance->twim;
		twim->INTENCLR = 0xffffffffu;
		twim->ENABLE = TWIM_ENABLE_ENABLE_Disabled;
		twim->PSEL.SCL = EMBAC_NRF_PSEL_DISCONNECTED;
		twim->PSEL.SDA = EMBAC_NRF_PSEL_DISCONNECTED;
	} else {
		NRF_TWIS_Type* twis = driver->_instance->twis;
		twis->INTENCLR = 0xffffffffu;
		if (driver->_listening) {
			embac_nrf_irq_release(driver->_instance->irq);
			driver->_listening = false;
		}
		twis->ENABLE = TWIS_ENABLE_ENABLE_Disabled;
		twis->PSEL.SCL = EMBAC_NRF_PSEL_DISCONNECTED;
		twis->PSEL.SDA = EMBAC_NRF_PSEL_DISCONNECTED;
	}
	embac_nrf_i2c_owners[driver->_instance->id] = NULL;
	embac_nrf_slot_release(driver->_instance->slot, driver);
	embac_nrf_pin_release(driver->_scl, driver);
	embac_nrf_pin_release(driver->_sda, driver);
	embac_nrf_clock_release(driver->_clocks);
	driver->_self = NULL;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_i2c_controller_build(
    const embac_i2c_controller_config_t* config,
    embac_i2c_controller_t* driver) {
	return build(config, driver, 1u);
}
embac_status_t embac_i2c_controller_deinit(embac_i2c_controller_t* driver) {
	return deinit(driver, 1u);
}
embac_status_t embac_i2c_target_build(const embac_i2c_target_config_t* config,
                                      embac_i2c_target_t* driver) {
	return build(config, driver, 2u);
}
embac_status_t embac_i2c_target_deinit(embac_i2c_target_t* driver) {
	return deinit(driver, 2u);
}

static embac_status_t twim_transfer(embac_i2c_controller_t* driver,
                                    uint8_t address, const uint8_t* tx,
                                    uint8_t* rx, size_t length,
                                    size_t* transferred, uint32_t timeout_ms) {
	if (transferred)
		*transferred = 0u;
	if (!valid(driver, 1u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_busy)
		return EMBAC_ERROR_RESOURCE_BUSY;
	const void* buf = tx ? (const void*)tx : (const void*)rx;
	if (address < 0x08u || address > 0x77u || length > 65535u ||
	    (length && (!buf || !embac_device_dma_memory(buf, length))))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;

	NRF_TWIM_Type* regs = driver->_instance->twim;
	driver->_busy = true;
	regs->ADDRESS = address;
	regs->EVENTS_STOPPED = 0u;
	regs->EVENTS_ERROR = 0u;
	regs->EVENTS_LASTTX = 0u;
	regs->EVENTS_LASTRX = 0u;
	(void)regs->EVENTS_STOPPED;
	regs->ERRORSRC = TWIM_ERRORSRC_OVERRUN_Msk | TWIM_ERRORSRC_ANACK_Msk |
	                 TWIM_ERRORSRC_DNACK_Msk;
	regs->SHORTS =
	    tx ? TWIM_SHORTS_LASTTX_STOP_Msk : TWIM_SHORTS_LASTRX_STOP_Msk;
	if (tx) {
		regs->DMA.TX.PTR = (uint32_t)(uintptr_t)tx;
		regs->DMA.TX.MAXCNT = (uint32_t)length;
		regs->TASKS_DMA.TX.START = 1u;
	} else {
		regs->DMA.RX.PTR = (uint32_t)(uintptr_t)rx;
		regs->DMA.RX.MAXCNT = (uint32_t)length;
		regs->TASKS_DMA.RX.START = 1u;
	}

	uint32_t start = embac_time_now_ms();
	for (;;) {
		if (regs->EVENTS_ERROR) {
			uint32_t err = regs->ERRORSRC;
			regs->ERRORSRC = err;
			regs->EVENTS_ERROR = 0u;
			regs->TASKS_STOP = 1u;
			status = (err & (TWIM_ERRORSRC_ANACK_Msk | TWIM_ERRORSRC_DNACK_Msk))
			             ? EMBAC_ERROR_NACK
			             : EMBAC_ERROR_IO;
			break;
		}
		if (regs->EVENTS_STOPPED) {
			status = EMBAC_OK;
			break;
		}
		if (embac_nrf_expired(start, timeout_ms)) {
			regs->TASKS_STOP = 1u;
			status = EMBAC_ERROR_TIMEOUT;
			break;
		}
		embac_nrf_poll();
	}
	regs->SHORTS = 0u;
	if (transferred)
		*transferred = tx ? regs->DMA.TX.AMOUNT : regs->DMA.RX.AMOUNT;
	driver->_busy = false;
	return status;
}

embac_status_t embac_i2c_controller_write(embac_i2c_controller_t* driver,
                                          uint8_t address, const uint8_t* data,
                                          size_t length, size_t* transferred,
                                          uint32_t timeout_ms) {
	return twim_transfer(driver, address, data, NULL, length, transferred,
	                     timeout_ms);
}

embac_status_t embac_i2c_controller_read(embac_i2c_controller_t* driver,
                                         uint8_t address, uint8_t* data,
                                         size_t length, size_t* transferred,
                                         uint32_t timeout_ms) {
	return twim_transfer(driver, address, NULL, data, length, transferred,
	                     timeout_ms);
}

embac_status_t embac_i2c_target_wait_address(embac_i2c_target_t* driver,
                                             embac_i2c_direction_t* direction,
                                             uint32_t timeout_ms) {
	if (!direction)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_listening || driver->_busy)
		return EMBAC_ERROR_RESOURCE_BUSY;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	NRF_TWIS_Type* regs = driver->_instance->twis;
	uint32_t start = embac_time_now_ms();
	for (;;) {
		if (regs->EVENTS_WRITE) {
			regs->EVENTS_WRITE = 0u;
			driver->_address_pending = true;
			driver->_direction = EMBAC_I2C_WRITE_TO_TARGET;
			*direction = driver->_direction;
			return EMBAC_OK;
		}
		if (regs->EVENTS_READ) {
			regs->EVENTS_READ = 0u;
			driver->_address_pending = true;
			driver->_direction = EMBAC_I2C_READ_FROM_TARGET;
			*direction = driver->_direction;
			return EMBAC_OK;
		}
		if (embac_nrf_expired(start, timeout_ms))
			return EMBAC_ERROR_TIMEOUT;
		embac_nrf_poll();
	}
}

embac_status_t embac_i2c_target_receive(embac_i2c_target_t* driver,
                                        uint8_t* data, size_t capacity,
                                        size_t* received, uint32_t timeout_ms) {
	if (received)
		*received = 0u;
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_listening || !driver->_address_pending ||
	    driver->_direction != EMBAC_I2C_WRITE_TO_TARGET)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (capacity && (!data || !embac_device_dma_memory(data, capacity) ||
	                 capacity > 65535u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	NRF_TWIS_Type* regs = driver->_instance->twis;
	regs->EVENTS_STOPPED = 0u;
	regs->DMA.RX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.RX.MAXCNT = (uint32_t)capacity;
	regs->TASKS_PREPARERX = 1u;
	status = embac_nrf_wait_nonzero(&regs->EVENTS_STOPPED, embac_time_now_ms(),
	                                timeout_ms);
	if (received)
		*received = regs->DMA.RX.AMOUNT;
	driver->_address_pending = false;
	return status;
}

embac_status_t embac_i2c_target_transmit(embac_i2c_target_t* driver,
                                         const uint8_t* data, size_t length,
                                         size_t* transferred,
                                         uint32_t timeout_ms) {
	if (transferred)
		*transferred = 0u;
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (driver->_listening || !driver->_address_pending ||
	    driver->_direction != EMBAC_I2C_READ_FROM_TARGET)
		return EMBAC_ERROR_RESOURCE_BUSY;
	if (length && (!data || !embac_device_dma_memory(data, length) ||
	               length > 65535u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	embac_status_t status = embac_nrf_timeout_valid(timeout_ms);
	if (status != EMBAC_OK)
		return status;
	NRF_TWIS_Type* regs = driver->_instance->twis;
	regs->EVENTS_STOPPED = 0u;
	regs->DMA.TX.PTR = (uint32_t)(uintptr_t)data;
	regs->DMA.TX.MAXCNT = (uint32_t)length;
	regs->TASKS_PREPARETX = 1u;
	status = embac_nrf_wait_nonzero(&regs->EVENTS_STOPPED, embac_time_now_ms(),
	                                timeout_ms);
	if (transferred)
		*transferred = regs->DMA.TX.AMOUNT;
	driver->_address_pending = false;
	return status;
}

embac_status_t embac_i2c_target_listen(embac_i2c_target_t* driver, uint8_t* rx,
                                       size_t capacity, uint8_t irq_priority) {
	if (!valid(driver, 2u))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (!rx || !capacity || capacity > 65535u ||
	    !embac_device_dma_memory(rx, capacity) || irq_priority >= 8u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	if (driver->_listening || driver->_address_pending) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	embac_status_t status =
	    embac_nrf_irq_acquire(driver->_instance->irq, irq_priority);
	if (status != EMBAC_OK) {
		embac_nrf_unlock(key);
		return status;
	}
	NRF_TWIS_Type* regs = driver->_instance->twis;
	driver->_rx = rx;
	driver->_rx_capacity = capacity;
	driver->_tx = NULL;
	driver->_tx_length = 0u;
	driver->_rx_length = 0u;
	driver->_request_ready = false;
	driver->_request_status = EMBAC_OK;
	driver->_listening = true;
	regs->DMA.RX.PTR = (uint32_t)(uintptr_t)rx;
	regs->DMA.RX.MAXCNT = (uint32_t)capacity;
	regs->INTENSET = TWIS_INTENSET_WRITE_Msk | TWIS_INTENSET_READ_Msk |
	                 TWIS_INTENSET_STOPPED_Msk | TWIS_INTENSET_ERROR_Msk;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_i2c_target_request(embac_i2c_target_t* driver,
                                        size_t* length,
                                        embac_status_t* status) {
	if (!length || !status)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 2u) || !driver->_listening)
		return EMBAC_ERROR_NOT_INITIALIZED;
	uint32_t key = embac_nrf_lock();
	if (!driver->_request_ready) {
		embac_nrf_unlock(key);
		return EMBAC_ERROR_RESOURCE_BUSY;
	}
	*length = driver->_rx_length;
	*status = driver->_request_status;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

embac_status_t embac_i2c_target_respond(embac_i2c_target_t* driver,
                                        const uint8_t* tx, size_t length) {
	if (!valid(driver, 2u) || !driver->_listening)
		return EMBAC_ERROR_NOT_INITIALIZED;
	if (length && (!tx || !embac_device_dma_memory(tx, length) ||
	               length > 65535u))
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	uint32_t key = embac_nrf_lock();
	driver->_tx = tx;
	driver->_tx_length = length;
	driver->_request_ready = false;
	NRF_TWIS_Type* regs = driver->_instance->twis;
	regs->DMA.TX.PTR = (uint32_t)(uintptr_t)tx;
	regs->DMA.TX.MAXCNT = (uint32_t)length;
	regs->TASKS_PREPARETX = 1u;
	embac_nrf_unlock(key);
	return EMBAC_OK;
}

void embac_i2c_target_on_irq(embac_i2c_target_t* driver) {
	if (!valid(driver, 2u) || !driver->_listening)
		return;
	NRF_TWIS_Type* regs = driver->_instance->twis;
	uint32_t key = embac_nrf_lock();
	if (regs->EVENTS_WRITE) {
		regs->EVENTS_WRITE = 0u;
		(void)regs->EVENTS_WRITE;
		regs->DMA.RX.PTR = (uint32_t)(uintptr_t)driver->_rx;
		regs->DMA.RX.MAXCNT = (uint32_t)driver->_rx_capacity;
		regs->TASKS_PREPARERX = 1u;
		driver->_receiving = true;
		driver->_request_status = EMBAC_OK;
	}
	if (regs->EVENTS_READ) {
		regs->EVENTS_READ = 0u;
		(void)regs->EVENTS_READ;
		regs->DMA.TX.PTR = (uint32_t)(uintptr_t)driver->_tx;
		regs->DMA.TX.MAXCNT = (uint32_t)driver->_tx_length;
		regs->TASKS_PREPARETX = 1u;
	}
	if (regs->EVENTS_ERROR) {
		uint32_t err = regs->ERRORSRC;
		regs->ERRORSRC = err;
		regs->EVENTS_ERROR = 0u;
		(void)regs->EVENTS_ERROR;
		driver->_request_status = (err & TWIS_ERRORSRC_OVERFLOW_Msk)
		                              ? EMBAC_ERROR_OVERFLOW
		                              : EMBAC_ERROR_IO;
	}
	if (regs->EVENTS_STOPPED) {
		regs->EVENTS_STOPPED = 0u;
		(void)regs->EVENTS_STOPPED;
		if (driver->_receiving) {
			driver->_rx_length = regs->DMA.RX.AMOUNT;
			driver->_receiving = false;
			driver->_request_ready = true;
		}
	}
	embac_nrf_unlock(key);
}
