#include "internal.h"
static bool instance_valid(stmini_i2c_instance_t instance) {
	for (unsigned i = 0; i < 3u; ++i)
		if (stmini_i2cs[i] == instance)
			return instance->regs != NULL;
	return false;
}
static bool valid(const stmini_i2c_t* driver, uint8_t role) {
	return driver && driver->_self == driver && driver->_role == role &&
	       instance_valid(driver->_instance) &&
	       stmini_i2c_owners[driver->_instance->id] == driver;
}
static uint64_t ceil_div(uint64_t a, uint64_t b) { return (a + b - 1u) / b; }
static bool timing(const stmini_i2c_config_t* config, uint32_t clock,
                   uint32_t* value, uint32_t* actual) {
	uint32_t hz = config->bus_frequency_hz;
	if (!clock || !hz || hz > 400000u || config->fall_time_ns > 300u ||
	    config->rise_time_ns > (hz <= 100000u ? 1000u : 300u))
		return false;
	/* DNF=0, analog filter enabled (50..260 ns). Work in picoseconds. */
	uint64_t tick = ceil_div(1000000000000ull, clock),
	         rise = (uint64_t)config->rise_time_ns * 1000u,
	         fall = (uint64_t)config->fall_time_ns * 1000u;
	uint64_t low_min = hz <= 100000u ? 4700000u : 1300000u,
	         high_min = hz <= 100000u ? 4000000u : 600000u;
	uint64_t setup = hz <= 100000u ? 250000u : 100000u,
	         hold_max = hz <= 100000u ? 3450000u : 900000u;
	uint64_t desired = ceil_div(1000000000000ull, hz), best = UINT64_MAX;
	uint64_t sync = rise + fall + 100000u + 4u * tick;
	int64_t data_min = (int64_t)fall - 50000 - (int64_t)(3u * tick);
	int64_t data_max = (int64_t)hold_max - (int64_t)rise - 260000 -
	                   (int64_t)(4u * tick);
	if (data_max < 0)
		return false;
	if (data_min < 0)
		data_min = 0;
	for (unsigned presc = 0; presc < 16u; ++presc) {
		uint64_t period = (presc + 1u) * tick;
		uint64_t scldel = ceil_div(rise + setup, period),
		         sdadel = ceil_div((uint64_t)data_min, period);
		if (!scldel || scldel > 16u || sdadel > 15u ||
		    sdadel * period > (uint64_t)data_max)
			continue;
		uint64_t min_low = ceil_div(low_min, period),
		         min_high = ceil_div(high_min, period);
		for (uint64_t low = min_low; low <= 256u; ++low) {
			uint64_t high = min_high;
			if (desired > sync + low * period) {
				uint64_t needed = ceil_div(desired - sync - low * period,
				                           period);
				if (needed > high)
					high = needed;
			}
			if (!high || high > 256u)
				continue;
			uint64_t total = (low + high) * period + sync;
			if (total >= desired && total < best) {
				best = total;
				*value = (presc << 28u) | ((uint32_t)(scldel - 1u) << 20u) |
				         ((uint32_t)sdadel << 16u) |
				         ((uint32_t)(high - 1u) << 8u) | (uint32_t)(low - 1u);
			}
		}
	}
	if (best == UINT64_MAX)
		return false;
	*actual = (uint32_t)(1000000000000ull / best);
	return true;
}
static stmini_status_t build(const stmini_i2c_config_t* config,
                             stmini_i2c_t* driver, uint8_t role) {
	if (!config || !driver || config->scl_pin == config->sda_pin ||
	    (role && (config->address_7bit < 8u || config->address_7bit > 0x77u)))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!instance_valid(config->instance))
		return STMINI_ERROR_UNSUPPORTED;
	if (!stmini_clocks_valid(config->clocks))
		return STMINI_ERROR_NOT_INITIALIZED;
	const stmini_route_t* scl = stmini_find_route(config->instance->routes,
	                                              config->instance->route_count,
	                                              config->scl_pin, ROUTE_SCL);
	const stmini_route_t* sda = stmini_find_route(config->instance->routes,
	                                              config->instance->route_count,
	                                              config->sda_pin, ROUTE_SDA);
	if (!scl || !sda)
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t timingr = 0u, actual = 0u;
	if (!timing(config, stmini_clocks_apb1_hz(config->clocks), &timingr,
	            &actual))
		return STMINI_ERROR_UNSUPPORTED;
	uint32_t key = stmini_lock();
	if (stmini_owner_used(driver) || stmini_i2c_owners[config->instance->id]) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	stmini_status_t status = stmini_clock_acquire(config->clocks);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_pin_claim(config->scl_pin, driver, false);
	if (status != STMINI_OK)
		goto fail_clock;
	status = stmini_pin_claim(config->sda_pin, driver, false);
	if (status != STMINI_OK)
		goto fail_scl;
	*config->instance->enable |= config->instance->enable_mask;
	(void)*config->instance->enable;
	RCC->CCIPR &= ~config->instance->kernel_mask;
	I2C_TypeDef* regs = config->instance->regs;
	regs->CR1 = 0u;
	regs->CR2 = 0u;
	regs->OAR1 = 0u;
	regs->OAR2 = 0u;
	regs->TIMINGR = timingr;
	stmini_gpio_pull_t pull = config->internal_pullups ? STMINI_GPIO_PULL_UP
	                                                   : STMINI_GPIO_PULL_NONE;
	stmini_pin_write(config->scl_pin, true);
	stmini_pin_write(config->sda_pin, true);
	stmini_pin_mode(config->scl_pin, 2u, true, pull, STMINI_GPIO_SPEED_HIGH,
	                scl->af);
	stmini_pin_mode(config->sda_pin, 2u, true, pull, STMINI_GPIO_SPEED_HIGH,
	                sda->af);
	if (role)
		regs->OAR1 = ((uint32_t)config->address_7bit << 1u) | I2C_OAR1_OA1EN;
	stmini_clear_flags(&regs->ICR, &regs->ISR,
	                   I2C_ICR_STOPCF | I2C_ICR_NACKCF | I2C_ICR_BERRCF |
	                       I2C_ICR_ARLOCF | I2C_ICR_OVRCF | I2C_ICR_TIMOUTCF |
	                       I2C_ICR_ADDRCF);
	regs->CR1 = I2C_CR1_PE |
	            ((role && !config->clock_stretching) ? I2C_CR1_NOSTRETCH : 0u);
	*driver = (stmini_i2c_t){._self = driver,
	                         ._instance = config->instance,
	                         ._clocks = config->clocks,
	                         ._scl = config->scl_pin,
	                         ._sda = config->sda_pin,
	                         ._actual_hz = actual,
	                         ._role = role};
	stmini_i2c_owners[config->instance->id] = driver;
	stmini_unlock(key);
	return STMINI_OK;
fail_scl:
	stmini_pin_release(config->scl_pin, driver);
fail_clock:
	stmini_clock_release(config->clocks);
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_i2c_controller_build(
    const stmini_i2c_controller_config_t* config,
    stmini_i2c_controller_t* driver) {
	return build(config, driver, 0u);
}
stmini_status_t stmini_i2c_target_build(
    const stmini_i2c_target_config_t* config, stmini_i2c_target_t* driver) {
	return build(config, driver, 1u);
}
static stmini_status_t error(I2C_TypeDef* regs) {
	uint32_t flags = regs->ISR;
	stmini_status_t status = STMINI_OK;
	if (flags & I2C_ISR_ARLO)
		status = STMINI_ERROR_ARBITRATION_LOST;
	else if (flags & I2C_ISR_BERR)
		status = STMINI_ERROR_IO;
	else if (flags & I2C_ISR_OVR)
		status = STMINI_ERROR_OVERFLOW;
	else if (flags & I2C_ISR_TIMEOUT)
		status = STMINI_ERROR_TIMEOUT;
	else if (flags & I2C_ISR_NACKF)
		status = STMINI_ERROR_NACK;
	if (status != STMINI_OK)
		stmini_clear_flags(&regs->ICR, &regs->ISR,
		                   flags & (I2C_ISR_ARLO | I2C_ISR_BERR | I2C_ISR_OVR |
		                            I2C_ISR_TIMEOUT | I2C_ISR_NACKF));
	return status;
}
static stmini_status_t wait_flag(I2C_TypeDef* regs, uint32_t flag,
                                 uint32_t start, uint32_t timeout_ms) {
	for (;;) {
		stmini_status_t status = error(regs);
		if (status != STMINI_OK)
			return status;
		if (regs->ISR & flag)
			return STMINI_OK;
		if (stmini_expired(start, timeout_ms))
			return STMINI_ERROR_TIMEOUT;
		stmini_poll();
	}
}
static void write_data(I2C_TypeDef* regs, uint8_t value) {
	regs->TXDR = value;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~I2C_ISR_TXIS;
#endif
}
static uint8_t read_data(I2C_TypeDef* regs) {
	uint8_t value = (uint8_t)regs->RXDR;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~I2C_ISR_RXNE;
#endif
	return value;
}
static void reset_transfer(I2C_TypeDef* regs) {
	uint32_t cr1 = regs->CR1;
	regs->CR1 = cr1 & ~I2C_CR1_PE;
	(void)regs->CR1;
	(void)regs->CR1;
	(void)regs->CR1;
	regs->CR2 = 0u;
#ifdef STMINI_HOST_TEST
	regs->ISR &= ~(I2C_ISR_BUSY | I2C_ISR_TXIS | I2C_ISR_RXNE | I2C_ISR_TCR |
	               I2C_ISR_TC);
#endif
	stmini_clear_flags(&regs->ICR, &regs->ISR,
	                   I2C_ICR_STOPCF | I2C_ICR_NACKCF | I2C_ICR_BERRCF |
	                       I2C_ICR_ARLOCF | I2C_ICR_OVRCF | I2C_ICR_TIMOUTCF |
	                       I2C_ICR_ADDRCF);
	regs->CR1 = cr1;
}
static stmini_status_t controller_transfer(stmini_i2c_t* driver,
                                           uint8_t address, const uint8_t* tx,
                                           uint8_t* rx, size_t length,
                                           size_t* transferred,
                                           uint32_t timeout_ms) {
	if (!transferred || !length || (!tx && !rx) || address < 8u ||
	    address > 0x77u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*transferred = 0u;
	if (!valid(driver, 0u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t key = stmini_lock();
	I2C_TypeDef* regs = driver->_instance->regs;
	if (driver->_busy || (regs->ISR & I2C_ISR_BUSY)) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	driver->_busy = true;
	stmini_unlock(key);
	uint32_t start = stmini_time_now_ms();
	stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_STOPCF | I2C_ICR_NACKCF);
	size_t remaining = length;
	bool first = true;
	while (remaining) {
		size_t chunk = remaining > 255u ? 255u : remaining;
		uint32_t mode = remaining > chunk ? I2C_CR2_RELOAD : I2C_CR2_AUTOEND;
		regs->CR2 = ((uint32_t)address << 1u) | (rx ? I2C_CR2_RD_WRN : 0u) |
		            ((uint32_t)chunk << I2C_CR2_NBYTES_Pos) | mode |
		            (first ? I2C_CR2_START : 0u);
#ifdef STMINI_HOST_TEST
		regs->ISR &=
		    ~I2C_ISR_TCR; /* Hardware clears TCR when NBYTES is reloaded. */
#endif
		first = false;
		for (size_t i = 0; i < chunk; ++i) {
			status = wait_flag(regs, rx ? I2C_ISR_RXNE : I2C_ISR_TXIS, start,
			                   timeout_ms);
			if (status != STMINI_OK)
				goto done;
			if (rx)
				rx[*transferred] = read_data(regs);
			else
				write_data(regs, tx[*transferred]);
			++*transferred;
			--remaining;
		}
		if (remaining) {
			status = wait_flag(regs, I2C_ISR_TCR, start, timeout_ms);
			if (status != STMINI_OK)
				goto done;
		}
	}
	status = wait_flag(regs, I2C_ISR_STOPF, start, timeout_ms);
done:
	if (status == STMINI_OK)
		stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_STOPCF);
	else if (status != STMINI_ERROR_ARBITRATION_LOST) {
		/* Do not issue STOP after ARLO: another controller owns the bus. */
		if (!(regs->ISR & I2C_ISR_STOPF) && (regs->ISR & I2C_ISR_BUSY))
			regs->CR2 |= I2C_CR2_STOP;
		if (stmini_wait_bits(&regs->ISR, I2C_ISR_STOPF, I2C_ISR_STOPF, start,
		                     timeout_ms) != STMINI_OK)
			reset_transfer(regs);
		else
			stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_STOPCF);
	}
	key = stmini_lock();
	driver->_busy = false;
	stmini_unlock(key);
	return status;
}
stmini_status_t stmini_i2c_controller_write(stmini_i2c_controller_t* driver,
                                            uint8_t address,
                                            const uint8_t* data, size_t length,
                                            size_t* transferred,
                                            uint32_t timeout_ms) {
	return controller_transfer(driver, address, data, NULL, length, transferred,
	                           timeout_ms);
}
stmini_status_t stmini_i2c_controller_read(stmini_i2c_controller_t* driver,
                                           uint8_t address, uint8_t* data,
                                           size_t length, size_t* transferred,
                                           uint32_t timeout_ms) {
	return controller_transfer(driver, address, NULL, data, length, transferred,
	                           timeout_ms);
}
stmini_status_t stmini_i2c_target_wait_address(
    stmini_i2c_target_t* driver, stmini_i2c_direction_t* direction,
    uint32_t timeout_ms) {
	if (!direction)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	if (driver->_busy)
		return STMINI_ERROR_RESOURCE_BUSY;
	driver->_busy = true;
	I2C_TypeDef* regs = driver->_instance->regs;
	if (!driver->_address_pending) {
		status = wait_flag(regs, I2C_ISR_ADDR, stmini_time_now_ms(),
		                   timeout_ms);
		if (status != STMINI_OK) {
			driver->_busy = false;
			return status;
		}
		driver->_direction = (regs->ISR & I2C_ISR_DIR)
		                         ? STMINI_I2C_READ_FROM_TARGET
		                         : STMINI_I2C_WRITE_TO_TARGET;
		driver->_address_pending = true;
	}
	*direction = driver->_direction;
	driver->_busy = false;
	return STMINI_OK;
}
static stmini_status_t target_transfer(stmini_i2c_t* driver, const uint8_t* tx,
                                       uint8_t* rx, bool sending,
                                       size_t capacity, size_t* transferred,
                                       uint32_t timeout_ms) {
	if (!transferred || (capacity && !(sending ? tx != NULL : rx != NULL)))
		return STMINI_ERROR_INVALID_CONFIGURATION;
	*transferred = 0u;
	if (!valid(driver, 1u))
		return STMINI_ERROR_NOT_INITIALIZED;
	stmini_status_t status = stmini_timeout_valid(timeout_ms);
	if (status != STMINI_OK)
		return status;
	uint32_t start = stmini_time_now_ms();
	stmini_i2c_direction_t direction;
	status = stmini_i2c_target_wait_address(driver, &direction, timeout_ms);
	if (status != STMINI_OK)
		return status;
	I2C_TypeDef* regs = driver->_instance->regs;
	if ((direction == STMINI_I2C_READ_FROM_TARGET) != sending) {
		reset_transfer(regs);
		driver->_address_pending = false;
		return STMINI_ERROR_PROTOCOL;
	}
	driver->_busy = true;
	driver->_address_pending = false;
	regs->CR2 &= ~I2C_CR2_NACK;
	stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_ADDRCF);
	bool overflow = false, nacked = false;
	for (;;) {
		uint32_t flags = regs->ISR;
		/* A controller NACK terminates target TX normally; wait for
		 * STOP/restart. */
		if (sending && (flags & I2C_ISR_NACKF)) {
			stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_NACKCF);
			nacked = true;
		}
		status = error(regs);
		if (status != STMINI_OK)
			break;
		if (!sending && (flags & I2C_ISR_RXNE)) {
			uint8_t byte = read_data(regs);
			if (*transferred < capacity)
				rx[(*transferred)++] = byte;
			else {
				overflow = true;
				regs->CR2 |= I2C_CR2_NACK;
			}
		}
		if (flags & I2C_ISR_STOPF) {
			stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_STOPCF);
			break;
		}
		if (flags & I2C_ISR_ADDR) {
			driver->_address_pending = true;
			driver->_direction = (flags & I2C_ISR_DIR)
			                         ? STMINI_I2C_READ_FROM_TARGET
			                         : STMINI_I2C_WRITE_TO_TARGET;
			break;
		}
		if (sending && !nacked && (flags & I2C_ISR_TXIS)) {
			if (*transferred < capacity)
				write_data(regs, tx[(*transferred)++]);
			else {
				write_data(regs, 0xffu);
				overflow = true;
			}
		}
		if (stmini_expired(start, timeout_ms)) {
			status = STMINI_ERROR_TIMEOUT;
			break;
		}
		stmini_poll();
	}
	if (status != STMINI_OK) {
		reset_transfer(regs);
		driver->_address_pending = false;
	}
	driver->_busy = false;
	return status == STMINI_OK && overflow ? STMINI_ERROR_OVERFLOW : status;
}
stmini_status_t stmini_i2c_target_receive(stmini_i2c_target_t* driver,
                                          uint8_t* data, size_t capacity,
                                          size_t* received,
                                          uint32_t timeout_ms) {
	return target_transfer(driver, NULL, data, false, capacity, received,
	                       timeout_ms);
}
stmini_status_t stmini_i2c_target_transmit(stmini_i2c_target_t* driver,
                                           const uint8_t* data, size_t length,
                                           size_t* transferred,
                                           uint32_t timeout_ms) {
	return target_transfer(driver, data, NULL, true, length, transferred,
	                       timeout_ms);
}
static stmini_status_t deinit(stmini_i2c_t* driver, uint8_t role) {
	if (!valid(driver, role))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (driver->_busy && !driver->_listening) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	if (driver->_listening) {
		stmini_irq_release(driver->_instance->event_irq);
		stmini_irq_release(driver->_instance->error_irq);
		driver->_listening = false;
		driver->_busy = false;
	}
	driver->_instance->regs->CR1 = 0u;
	driver->_instance->regs->OAR1 = 0u;
	*driver->_instance->enable &= ~driver->_instance->enable_mask;
	stmini_pin_release(driver->_scl, driver);
	stmini_pin_release(driver->_sda, driver);
	stmini_i2c_owners[driver->_instance->id] = NULL;
	stmini_clock_release(driver->_clocks);
	driver->_self = NULL;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_i2c_controller_deinit(stmini_i2c_controller_t* driver) {
	return deinit(driver, 0u);
}
stmini_status_t stmini_i2c_target_deinit(stmini_i2c_target_t* driver) {
	return deinit(driver, 1u);
}

/* RM0440 target mode: leave ADDR asserted to stretch while foreground handles
 * the completed request. RXNE must be drained before STOP/ADDR. Flush TXDR at
 * each read address, so an early controller NACK cannot leak a prefetched byte.
 */
static void target_flush_tx(I2C_TypeDef* regs) {
#ifdef STMINI_HOST_TEST
	regs->ISR |= I2C_ISR_TXE;
	regs->ISR &= ~I2C_ISR_TXIS;
#else
	regs->ISR = I2C_ISR_TXE;
#endif
}
static void target_publish(stmini_i2c_t* driver) {
	driver->_receiving = false;
	driver->_request_ready = true;
	driver->_instance->regs->CR1 &= ~(I2C_CR1_ADDRIE | I2C_CR1_RXIE |
	                                  I2C_CR1_TXIE);
}
stmini_status_t stmini_i2c_target_listen(stmini_i2c_target_t* driver,
                                         uint8_t* rx, size_t capacity,
                                         uint8_t priority) {
	if (!rx || !capacity || priority >= 16u)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u))
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (driver->_busy || driver->_address_pending ||
	    (driver->_instance->regs->ISR & I2C_ISR_BUSY)) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	if (driver->_instance->regs->CR1 & I2C_CR1_NOSTRETCH) {
		stmini_unlock(key);
		return STMINI_ERROR_UNSUPPORTED;
	}
	stmini_status_t status = stmini_irq_acquire(driver->_instance->event_irq,
	                                            priority);
	if (status != STMINI_OK) {
		stmini_unlock(key);
		return status;
	}
	status = stmini_irq_acquire(driver->_instance->error_irq, priority);
	if (status != STMINI_OK) {
		stmini_irq_release(driver->_instance->event_irq);
		stmini_unlock(key);
		return status;
	}
	driver->_rx = rx;
	driver->_rx_capacity = capacity;
	driver->_rx_length = 0u;
	driver->_tx = NULL;
	driver->_tx_length = 0u;
	driver->_tx_position = 0u;
	driver->_request_status = STMINI_OK;
	driver->_request_ready = false;
	driver->_receiving = false;
	driver->_listening = true;
	driver->_busy = true;
	driver->_instance->regs->CR1 |= I2C_CR1_ADDRIE | I2C_CR1_STOPIE |
	                                I2C_CR1_NACKIE | I2C_CR1_ERRIE;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_i2c_target_request(stmini_i2c_target_t* driver,
                                          size_t* length,
                                          stmini_status_t* status) {
	if (!length || !status)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u) || !driver->_listening)
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	if (!driver->_request_ready) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	*length = driver->_rx_length;
	*status = driver->_request_status;
	stmini_unlock(key);
	return STMINI_OK;
}
stmini_status_t stmini_i2c_target_respond(stmini_i2c_target_t* driver,
                                          const uint8_t* tx, size_t length) {
	if (!tx && length)
		return STMINI_ERROR_INVALID_CONFIGURATION;
	if (!valid(driver, 1u) || !driver->_listening)
		return STMINI_ERROR_NOT_INITIALIZED;
	uint32_t key = stmini_lock();
	I2C_TypeDef* regs = driver->_instance->regs;
	if (!driver->_request_ready &&
	    ((regs->ISR & I2C_ISR_BUSY) || driver->_receiving)) {
		stmini_unlock(key);
		return STMINI_ERROR_RESOURCE_BUSY;
	}
	driver->_tx = tx;
	driver->_tx_length = length;
	driver->_tx_position = 0u;
	driver->_request_ready = false;
	regs->CR1 |= I2C_CR1_ADDRIE;
	stmini_unlock(key);
	return STMINI_OK;
}
void stmini_i2c_target_on_irq(stmini_i2c_target_t* driver) {
	if (!valid(driver, 1u) || !driver->_listening)
		return;
	I2C_TypeDef* regs = driver->_instance->regs;
	uint32_t flags = regs->ISR;
	uint32_t errors = flags & (I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR |
	                           I2C_ISR_TIMEOUT);
	if (errors) {
		driver->_request_status = (errors & I2C_ISR_OVR) ? STMINI_ERROR_OVERFLOW
		                                                 : STMINI_ERROR_IO;
		reset_transfer(regs);
		target_publish(driver);
		return;
	}
	if ((flags & I2C_ISR_RXNE) && driver->_receiving) {
		uint8_t byte = read_data(regs);
		if (driver->_rx_length < driver->_rx_capacity)
			driver->_rx[driver->_rx_length++] = byte;
		else
			driver->_request_status = STMINI_ERROR_OVERFLOW;
	}
	if (flags & I2C_ISR_NACKF) {
		stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_NACKCF);
		regs->CR1 &= ~I2C_CR1_TXIE;
		target_flush_tx(regs);
	}
	if (flags & I2C_ISR_STOPF) {
		stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_STOPCF);
		regs->CR1 &= ~(I2C_CR1_TXIE | I2C_CR1_RXIE);
		if (driver->_receiving)
			target_publish(driver);
	}
	if ((flags & I2C_ISR_ADDR) && (regs->CR1 & I2C_CR1_ADDRIE)) {
		if (driver->_receiving)
			target_publish(driver);
		if (!driver->_request_ready) {
			regs->CR1 &= ~(I2C_CR1_TXIE | I2C_CR1_RXIE);
			regs->CR2 &= ~I2C_CR2_NACK;
			if (flags & I2C_ISR_DIR) {
				driver->_tx_position = 0u;
				target_flush_tx(regs);
				regs->CR1 |= I2C_CR1_TXIE;
			} else {
				driver->_rx_length = 0u;
				driver->_request_status = STMINI_OK;
				driver->_receiving = true;
				regs->CR1 |= I2C_CR1_RXIE;
			}
			stmini_clear_flags(&regs->ICR, &regs->ISR, I2C_ICR_ADDRCF);
			return; /* Re-read TXIS after clearing ADDR on the next interrupt.
			         */
		}
	}
	if ((regs->ISR & I2C_ISR_TXIS) && (regs->CR1 & I2C_CR1_TXIE)) {
		uint8_t byte = driver->_tx_position < driver->_tx_length
		                   ? driver->_tx[driver->_tx_position++]
		                   : 0xffu;
		write_data(regs, byte);
	}
}
