/* C11 single-shot ADC example; compile against the selected embac device. */
#include <embac/hal/adc.h>
#include <stdint.h>

embac_status_t example_adc_open(embac_adc_instance_t instance,
                                const embac_clocks_t* clocks, embac_pin_t pin,
                                uint8_t resolution_bits, embac_adc_t* adc) {
	embac_adc_config_t config = embac_adc_config(instance);
	embac_adc_with_clocks(&config, clocks);
	embac_adc_with_pin(&config, pin);
	embac_adc_with_resolution_bits(&config, resolution_bits);
	return embac_adc_build(&config, adc);
}

embac_status_t example_adc_sample(embac_adc_t* adc, uint16_t* raw,
                                  uint32_t timeout_ms) {
	return embac_adc_read_raw(adc, raw, timeout_ms);
}
