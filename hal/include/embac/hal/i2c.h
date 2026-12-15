/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_I2C_H
#define EMBAC_HAL_I2C_H

#include "gpio.h"
typedef struct {
	embac_i2c_instance_t instance;
	const embac_clocks_t* clocks;
	embac_pin_t scl_pin, sda_pin;
	uint32_t bus_frequency_hz, rise_time_ns, fall_time_ns;
	uint8_t address_7bit;
	bool internal_pullups, clock_stretching;
} embac_i2c_config_t;
typedef embac_i2c_config_t embac_i2c_controller_config_t;
typedef embac_i2c_config_t embac_i2c_target_config_t;
typedef enum {
	EMBAC_I2C_WRITE_TO_TARGET,
	EMBAC_I2C_READ_FROM_TARGET
} embac_i2c_direction_t;
typedef struct {
	const void* _self;
	embac_i2c_instance_t _instance;
	const embac_clocks_t* _clocks;
	embac_pin_t _scl, _sda;
	uint32_t _actual_hz;
	uint8_t _role;
	bool _busy, _address_pending;
	embac_i2c_direction_t _direction;
	uint8_t* _rx;
	const uint8_t* _tx;
	size_t _rx_capacity, _tx_length;
	volatile size_t _rx_length, _tx_position;
	volatile bool _listening, _request_ready, _receiving;
	volatile embac_status_t _request_status;
} embac_i2c_t;
typedef embac_i2c_t embac_i2c_controller_t;
typedef embac_i2c_t embac_i2c_target_t;
static inline embac_i2c_config_t embac_i2c_config(
    embac_i2c_instance_t instance) {
	return (embac_i2c_config_t){.instance = instance,
	                             .scl_pin = EMBAC_PIN_NONE,
	                             .sda_pin = EMBAC_PIN_NONE,
	                             .bus_frequency_hz = 100000u,
	                             .rise_time_ns = 1000u,
	                             .fall_time_ns = 300u,
	                             .clock_stretching = true};
}
static inline embac_i2c_controller_config_t embac_i2c_controller_config(
    embac_i2c_instance_t instance) {
	return embac_i2c_config(instance);
}
static inline void embac_i2c_controller_with_clocks(
    embac_i2c_controller_config_t* config, const embac_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void embac_i2c_controller_with_scl_pin(
    embac_i2c_controller_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->scl_pin = value;
}
static inline void embac_i2c_controller_with_sda_pin(
    embac_i2c_controller_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->sda_pin = value;
}
static inline void embac_i2c_controller_with_internal_pullups(
    embac_i2c_controller_config_t* config, bool value) {
	if (config != NULL)
		config->internal_pullups = value;
}
static inline void embac_i2c_controller_with_bus_frequency_hz(
    embac_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->bus_frequency_hz = value;
}
static inline void embac_i2c_controller_with_rise_time_ns(
    embac_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->rise_time_ns = value;
}
static inline void embac_i2c_controller_with_fall_time_ns(
    embac_i2c_controller_config_t* config, uint32_t value) {
	if (config != NULL)
		config->fall_time_ns = value;
}
embac_status_t embac_i2c_controller_build(
    const embac_i2c_controller_config_t* config,
    embac_i2c_controller_t* driver);
embac_status_t embac_i2c_controller_deinit(embac_i2c_controller_t* driver);
static inline embac_i2c_target_config_t embac_i2c_target_config(
    embac_i2c_instance_t instance) {
	return embac_i2c_config(instance);
}
static inline void embac_i2c_target_with_clocks(
    embac_i2c_target_config_t* config, const embac_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void embac_i2c_target_with_scl_pin(
    embac_i2c_target_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->scl_pin = value;
}
static inline void embac_i2c_target_with_sda_pin(
    embac_i2c_target_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->sda_pin = value;
}
static inline void embac_i2c_target_with_internal_pullups(
    embac_i2c_target_config_t* config, bool value) {
	if (config != NULL)
		config->internal_pullups = value;
}
static inline void embac_i2c_target_with_address_7bit(
    embac_i2c_target_config_t* config, uint8_t value) {
	if (config != NULL)
		config->address_7bit = value;
}
static inline void embac_i2c_target_with_clock_stretching(
    embac_i2c_target_config_t* config, bool value) {
	if (config != NULL)
		config->clock_stretching = value;
}
embac_status_t embac_i2c_target_build(
    const embac_i2c_target_config_t* config, embac_i2c_target_t* driver);
embac_status_t embac_i2c_target_deinit(embac_i2c_target_t* driver);

embac_status_t embac_i2c_controller_write(embac_i2c_controller_t* driver,
                                            uint8_t address,
                                            const uint8_t* data, size_t length,
                                            size_t* transferred,
                                            uint32_t timeout_ms);
embac_status_t embac_i2c_controller_read(embac_i2c_controller_t* driver,
                                           uint8_t address, uint8_t* data,
                                           size_t length, size_t* transferred,
                                           uint32_t timeout_ms);
/* wait_address leaves ADDR pending (clock stretching when enabled) until the
 * matching receive/transmit starts. Service promptly; deinit releases it. */
embac_status_t embac_i2c_target_wait_address(
    embac_i2c_target_t* driver, embac_i2c_direction_t* direction,
    uint32_t timeout_ms);
embac_status_t embac_i2c_target_receive(embac_i2c_target_t* driver,
                                          uint8_t* data, size_t capacity,
                                          size_t* received,
                                          uint32_t timeout_ms);
embac_status_t embac_i2c_target_transmit(embac_i2c_target_t* driver,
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
embac_status_t embac_i2c_target_listen(embac_i2c_target_t* driver,
                                         uint8_t* rx, size_t capacity,
                                         uint8_t irq_priority);
embac_status_t embac_i2c_target_request(embac_i2c_target_t* driver,
                                          size_t* length,
                                          embac_status_t* status);
embac_status_t embac_i2c_target_respond(embac_i2c_target_t* driver,
                                          const uint8_t* tx, size_t length);
void embac_i2c_target_on_irq(embac_i2c_target_t* driver);

#endif
