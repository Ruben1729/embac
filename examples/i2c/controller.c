/* C11 peripheral example; compile against the selected embac device. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <embac/hal/i2c.h>

embac_status_t example_i2c_controller_open(
    embac_i2c_instance_t instance, embac_pin_t scl_pin, embac_pin_t sda_pin,
    const embac_clocks_t* clocks, uint32_t bus_frequency_hz,
    bool internal_pullups, embac_i2c_controller_t* i2c) {
	embac_i2c_controller_config_t config =
	    embac_i2c_controller_config(instance);
	embac_i2c_controller_with_clocks(&config, clocks);
	embac_i2c_controller_with_scl_pin(&config, scl_pin);
	embac_i2c_controller_with_sda_pin(&config, sda_pin);
	embac_i2c_controller_with_bus_frequency_hz(&config, bus_frequency_hz);
	embac_i2c_controller_with_internal_pullups(&config, internal_pullups);
	return embac_i2c_controller_build(&config, i2c);
}

embac_status_t example_i2c_write(embac_i2c_controller_t* i2c,
                                  uint8_t address_7bit, const uint8_t* data,
                                  size_t length, size_t* transferred,
                                  uint32_t timeout_ms) {
	return embac_i2c_controller_write(i2c, address_7bit, data, length,
	                                   transferred, timeout_ms);
}
