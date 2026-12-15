/* C11 peripheral example; compile against the selected embac device. */
#include <stdbool.h>
#include <stdint.h>
#include <embac/hal/i2c.h>

embac_status_t example_i2c_target_open(
    embac_i2c_instance_t instance, embac_pin_t scl_pin, embac_pin_t sda_pin,
    const embac_clocks_t* clocks, uint8_t address_7bit, bool internal_pullups,
    bool clock_stretching, embac_i2c_target_t* i2c) {
	embac_i2c_target_config_t config = embac_i2c_target_config(instance);
	embac_i2c_target_with_clocks(&config, clocks);
	embac_i2c_target_with_scl_pin(&config, scl_pin);
	embac_i2c_target_with_sda_pin(&config, sda_pin);
	embac_i2c_target_with_address_7bit(&config, address_7bit);
	embac_i2c_target_with_internal_pullups(&config, internal_pullups);
	embac_i2c_target_with_clock_stretching(&config, clock_stretching);
	return embac_i2c_target_build(&config, i2c);
}
