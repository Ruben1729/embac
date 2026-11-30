/* C11 peripheral example; compile against the selected stmini device. */
#include <stdint.h>
#include <stmini/hal/dac.h>

stmini_status_t example_dac_channel_open(stmini_dac_channel_instance_t instance,
                                         uint8_t resolution_bits,
                                         uint16_t initial_code,
                                         stmini_dac_channel_t* channel) {
	stmini_dac_channel_config_t config = stmini_dac_channel_config(instance);
	stmini_dac_channel_with_resolution_bits(&config, resolution_bits);
	stmini_dac_channel_with_output_route(&config, STMINI_DAC_INTERNAL_ONLY);
	stmini_dac_channel_with_trigger(&config, STMINI_DAC_TRIGGER_SOFTWARE);
	stmini_dac_channel_with_initial_value_raw(&config, initial_code);
	return stmini_dac_channel_build(&config, channel);
}

stmini_status_t example_dac_channel_write(stmini_dac_channel_t* channel,
                                          uint16_t code, uint32_t timeout_ms) {
	return stmini_dac_channel_write_raw(channel, code, timeout_ms);
}
