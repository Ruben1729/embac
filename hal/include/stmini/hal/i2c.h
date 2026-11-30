/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_I2C_H
#define STMINI_HAL_I2C_H

#include "gpio.h"
typedef struct {
	stmini_i2c_instance_t instance;
	const stmini_clocks_t* clocks;
	stmini_pin_t scl_pin, sda_pin;
	uint32_t bus_frequency_hz, rise_time_ns, fall_time_ns;
	uint8_t address_7bit;
	bool internal_pullups, clock_stretching;
} stmini_i2c_config_t;
typedef stmini_i2c_config_t stmini_i2c_controller_config_t;
typedef stmini_i2c_config_t stmini_i2c_target_config_t;
typedef enum {
	STMINI_I2C_WRITE_TO_TARGET,
	STMINI_I2C_READ_FROM_TARGET
} stmini_i2c_direction_t;
typedef struct {
	const void* _self;
	stmini_i2c_instance_t _instance;
	const stmini_clocks_t* _clocks;
	stmini_pin_t _scl, _sda;
	uint32_t _actual_hz;
	uint8_t _role;
	bool _busy, _address_pending;
	stmini_i2c_direction_t _direction;
	uint8_t* _rx;
	const uint8_t* _tx;
	size_t _rx_capacity, _tx_length;
	volatile size_t _rx_length, _tx_position;
	volatile bool _listening, _request_ready, _receiving;
	volatile stmini_status_t _request_status;
} stmini_i2c_t;
typedef stmini_i2c_t stmini_i2c_controller_t;
typedef stmini_i2c_t stmini_i2c_target_t;
static inline stmini_i2c_config_t stmini_i2c_config(
    stmini_i2c_instance_t instance) {
	return (stmini_i2c_config_t){.instance = instance,
	                             .scl_pin = STMINI_PIN_NONE,
	                             .sda_pin = STMINI_PIN_NONE,
	                             .bus_frequency_hz = 100000u,
	                             .rise_time_ns = 1000u,
	                             .fall_time_ns = 300u,
	                             .clock_stretching = true};
}
static inline stmini_i2c_controller_config_t stmini_i2c_controller_config(
    stmini_i2c_instance_t instance) {
	return stmini_i2c_config(instance);
}
static inline void stmini_i2c_controller_with_clocks(
    stmini_i2c_controller_config_t* config, const stmini_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void stmini_i2c_controller_with_scl_pin(
    stmini_i2c_controller_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->scl_pin = value;
}
static inline void stmini_i2c_controller_with_sda_pin(
    stmini_i2c_controller_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->sda_pin = value;
}
static inline void stmini_i2c_controller_with_internal_pullups(
    stmini_i2c_controller_config_t* config, bool value) {
	if (config != NULL)
		config->internal_pullups = value;
}
static inline void stmini_i2c_controller_with_bus_frequency_hz(
    stmini_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->bus_frequency_hz = value;
}
static inline void stmini_i2c_controller_with_rise_time_ns(
    stmini_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->rise_time_ns = value;
}
static inline void stmini_i2c_controller_with_fall_time_ns(
    stmini_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->fall_time_ns = value;
}
stmini_status_t stmini_i2c_controller_build(
    const stmini_i2c_controller_config_t* config,
    stmini_i2c_controller_t* driver);
stmini_status_t stmini_i2c_controller_deinit(stmini_i2c_controller_t* driver);
static inline stmini_i2c_target_config_t stmini_i2c_target_config(
    stmini_i2c_instance_t instance) {
	return stmini_i2c_config(instance);
}
static inline void stmini_i2c_target_with_clocks(
    stmini_i2c_target_config_t* config, const stmini_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void stmini_i2c_target_with_scl_pin(
    stmini_i2c_target_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->scl_pin = value;
}
static inline void stmini_i2c_target_with_sda_pin(
    stmini_i2c_target_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->sda_pin = value;
}
static inline void stmini_i2c_target_with_internal_pullups(
    stmini_i2c_target_config_t* config, bool value) {
	if (config != NULL)
		config->internal_pullups = value;
}
static inline void stmini_i2c_target_with_address_7bit(
    stmini_i2c_target_config_t* config, uint8_t value) {
	if (config != NULL)
		config->address_7bit = value;
}
static inline void stmini_i2c_target_with_clock_stretching(
    stmini_i2c_target_config_t* config, bool value) {
	if (config != NULL)
		config->clock_stretching = value;
}
stmini_status_t stmini_i2c_target_build(
    const stmini_i2c_target_config_t* config, stmini_i2c_target_t* driver);
stmini_status_t stmini_i2c_target_deinit(stmini_i2c_target_t* driver);

stmini_status_t stmini_i2c_controller_write(stmini_i2c_controller_t* driver,
                                            uint8_t address,
                                            const uint8_t* data, size_t length,
                                            size_t* transferred,
                                            uint32_t timeout_ms);
stmini_status_t stmini_i2c_controller_read(stmini_i2c_controller_t* driver,
                                           uint8_t address, uint8_t* data,
                                           size_t length, size_t* transferred,
                                           uint32_t timeout_ms);
/* wait_address leaves ADDR pending (clock stretching when enabled) until the
 * matching receive/transmit starts. Service promptly; deinit releases it. */
stmini_status_t stmini_i2c_target_wait_address(
    stmini_i2c_target_t* driver, stmini_i2c_direction_t* direction,
    uint32_t timeout_ms);
stmini_status_t stmini_i2c_target_receive(stmini_i2c_target_t* driver,
                                          uint8_t* data, size_t capacity,
                                          size_t* received,
                                          uint32_t timeout_ms);
stmini_status_t stmini_i2c_target_transmit(stmini_i2c_target_t* driver,
                                           const uint8_t* data, size_t length,
                                           size_t* transferred,
                                           uint32_t timeout_ms);

/* Interrupt-driven target mailbox, mutually exclusive with blocking transfers.
 * Storage and buffers must remain at stable addresses. Clock stretching
 * required. One request is published at STOP or repeated START; subsequent ADDR
 * remains stretched until respond(). No application callbacks execute in IRQ
 * context. Empty writes are published too. Overflow/error requests must not be
 * executed. TX beyond response length returns 0xff. Reads may end early, NACK
 * is normal. listen() starts with an empty (0xff) response. Call respond() to
 * seed it. request() returns RESOURCE_BUSY when nothing is ready, without
 * modifying out. Respond only when idle (seeding) or a request is ready; old
 * response storage must remain immutable until that point. respond() releases a
 * queued address. Driver deinit stops listening and releases IRQs. No
 * concurrent API callers. */
stmini_status_t stmini_i2c_target_listen(stmini_i2c_target_t* driver,
                                         uint8_t* rx, size_t capacity,
                                         uint8_t irq_priority);
stmini_status_t stmini_i2c_target_request(stmini_i2c_target_t* driver,
                                          size_t* length,
                                          stmini_status_t* status);
stmini_status_t stmini_i2c_target_respond(stmini_i2c_target_t* driver,
                                          const uint8_t* tx, size_t length);
void stmini_i2c_target_on_irq(stmini_i2c_target_t* driver);

#endif
