/* C11 peripheral example; compile against the selected embac device. */
#include <embac/hal/comparator.h>
#include <embac/hal/dac.h>

embac_status_t example_comparator_open(
    embac_comparator_instance_t instance, embac_pin_t positive_pin,
    embac_pin_t output_pin, const embac_dac_channel_t* reference,
    embac_comparator_hysteresis_t hysteresis,
    embac_comparator_t* comparator) {
	embac_comparator_config_t config = embac_comparator_config(instance);
	embac_comparator_with_positive_pin(&config, positive_pin);
	embac_comparator_with_negative_dac(&config, reference);
	embac_comparator_with_output_pin(&config, output_pin);
	embac_comparator_with_hysteresis(&config, hysteresis);
	embac_comparator_with_output_polarity(&config,
	                                       EMBAC_COMPARATOR_NON_INVERTED);
	return embac_comparator_build(&config, comparator);
}

embac_status_t example_comparator_read(const embac_comparator_t* comparator,
                                        embac_comparator_level_t* level) {
	return embac_comparator_read(comparator, level);
}
