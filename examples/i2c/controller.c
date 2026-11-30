/* C11 peripheral example; compile against the selected stmini device. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stmini/hal/i2c.h>

stmini_status_t example_i2c_controller_open(
    stmini_i2c_instance_t instance, stmini_pin_t scl_pin, stmini_pin_t sda_pin,
    const stmini_clocks_t* clocks, uint32_t bus_frequency_hz,
    bool internal_pullups, stmini_i2c_controller_t* i2c) {
	stmini_i2c_controller_config_t config =
	    stmini_i2c_controller_config(instance);
	stmini_i2c_controller_with_clocks(&config, clocks);
	stmini_i2c_controller_with_scl_pin(&config, scl_pin);
	stmini_i2c_controller_with_sda_pin(&config, sda_pin);
	stmini_i2c_controller_with_bus_frequency_hz(&config, bus_frequency_hz);
	stmini_i2c_controller_with_internal_pullups(&config, internal_pullups);
	return stmini_i2c_controller_build(&config, i2c);
}

stmini_status_t example_i2c_write(stmini_i2c_controller_t* i2c,
                                  uint8_t address_7bit, const uint8_t* data,
                                  size_t length, size_t* transferred,
                                  uint32_t timeout_ms) {
	return stmini_i2c_controller_write(i2c, address_7bit, data, length,
	                                   transferred, timeout_ms);
}
