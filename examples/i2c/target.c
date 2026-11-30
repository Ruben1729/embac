/* C11 peripheral example; compile against the selected stmini device. */
#include <stdbool.h>
#include <stdint.h>
#include <stmini/hal/i2c.h>

stmini_status_t example_i2c_target_open(
    stmini_i2c_instance_t instance, stmini_pin_t scl_pin, stmini_pin_t sda_pin,
    const stmini_clocks_t* clocks, uint8_t address_7bit, bool internal_pullups,
    bool clock_stretching, stmini_i2c_target_t* i2c) {
	stmini_i2c_target_config_t config = stmini_i2c_target_config(instance);
	stmini_i2c_target_with_clocks(&config, clocks);
	stmini_i2c_target_with_scl_pin(&config, scl_pin);
	stmini_i2c_target_with_sda_pin(&config, sda_pin);
	stmini_i2c_target_with_address_7bit(&config, address_7bit);
	stmini_i2c_target_with_internal_pullups(&config, internal_pullups);
	stmini_i2c_target_with_clock_stretching(&config, clock_stretching);
	return stmini_i2c_target_build(&config, i2c);
}
