/* C11 peripheral example; compile against the selected stmini device. */
#include <stmini/hal/comparator.h>
#include <stmini/hal/dac.h>

stmini_status_t example_comparator_open(
    stmini_comparator_instance_t instance, stmini_pin_t positive_pin,
    stmini_pin_t output_pin, const stmini_dac_channel_t* reference,
    stmini_comparator_hysteresis_t hysteresis,
    stmini_comparator_t* comparator) {
	stmini_comparator_config_t config = stmini_comparator_config(instance);
	stmini_comparator_with_positive_pin(&config, positive_pin);
	stmini_comparator_with_negative_dac(&config, reference);
	stmini_comparator_with_output_pin(&config, output_pin);
	stmini_comparator_with_hysteresis(&config, hysteresis);
	stmini_comparator_with_output_polarity(&config,
	                                       STMINI_COMPARATOR_NON_INVERTED);
	return stmini_comparator_build(&config, comparator);
}

stmini_status_t example_comparator_read(const stmini_comparator_t* comparator,
                                        stmini_comparator_level_t* level) {
	return stmini_comparator_read(comparator, level);
}
