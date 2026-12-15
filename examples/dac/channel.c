/* C11 peripheral example; compile against the selected embac device. */
#include <stdint.h>
#include <embac/hal/dac.h>

embac_status_t example_dac_channel_open(embac_dac_channel_instance_t instance,
                                         uint8_t resolution_bits,
                                         uint16_t initial_code,
                                         embac_dac_channel_t* channel) {
	embac_dac_channel_config_t config = embac_dac_channel_config(instance);
	embac_dac_channel_with_resolution_bits(&config, resolution_bits);
	embac_dac_channel_with_output_route(&config, EMBAC_DAC_INTERNAL_ONLY);
	embac_dac_channel_with_trigger(&config, EMBAC_DAC_TRIGGER_SOFTWARE);
	embac_dac_channel_with_initial_value_raw(&config, initial_code);
	return embac_dac_channel_build(&config, channel);
}

embac_status_t example_dac_channel_write(embac_dac_channel_t* channel,
                                          uint16_t code, uint32_t timeout_ms) {
	return embac_dac_channel_write_raw(channel, code, timeout_ms);
}
