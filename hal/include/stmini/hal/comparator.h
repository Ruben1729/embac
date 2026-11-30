/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_COMPARATOR_H
#define STMINI_HAL_COMPARATOR_H

#include "dac.h"
#include "gpio.h"
typedef enum {
	STMINI_COMPARATOR_HYSTERESIS_NONE,
	STMINI_COMPARATOR_HYSTERESIS_10MV,
	STMINI_COMPARATOR_HYSTERESIS_20MV,
	STMINI_COMPARATOR_HYSTERESIS_30MV,
	STMINI_COMPARATOR_HYSTERESIS_40MV,
	STMINI_COMPARATOR_HYSTERESIS_50MV,
	STMINI_COMPARATOR_HYSTERESIS_60MV,
	STMINI_COMPARATOR_HYSTERESIS_70MV
} stmini_comparator_hysteresis_t;
typedef enum {
	STMINI_COMPARATOR_NON_INVERTED,
	STMINI_COMPARATOR_INVERTED
} stmini_comparator_polarity_t;
typedef enum {
	STMINI_COMPARATOR_LOW,
	STMINI_COMPARATOR_HIGH
} stmini_comparator_level_t;
typedef struct {
	stmini_comparator_instance_t instance;
	stmini_pin_t positive_pin, output_pin;
	const stmini_dac_channel_t* negative_dac;
	stmini_comparator_hysteresis_t hysteresis;
	stmini_comparator_polarity_t output_polarity;
} stmini_comparator_config_t;
typedef struct {
	const void* _self;
	stmini_comparator_instance_t _instance;
	const stmini_clocks_t* _clocks;
	const stmini_dac_channel_t* _reference;
	stmini_pin_t _positive_pin, _output_pin;
} stmini_comparator_t;
static inline stmini_comparator_config_t stmini_comparator_config(
    stmini_comparator_instance_t instance) {
	return (stmini_comparator_config_t){.instance = instance,
	                                    .positive_pin = STMINI_PIN_NONE,
	                                    .output_pin = STMINI_PIN_NONE};
}
static inline void stmini_comparator_with_positive_pin(
    stmini_comparator_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->positive_pin = value;
}
static inline void stmini_comparator_with_output_pin(
    stmini_comparator_config_t* config, stmini_pin_t value) {
	if (config != NULL)
		config->output_pin = value;
}
static inline void stmini_comparator_with_negative_dac(
    stmini_comparator_config_t* config, const stmini_dac_channel_t* value) {
	if (config != NULL)
		config->negative_dac = value;
}
static inline void stmini_comparator_with_hysteresis(
    stmini_comparator_config_t* config, stmini_comparator_hysteresis_t value) {
	if (config != NULL)
		config->hysteresis = value;
}
static inline void stmini_comparator_with_output_polarity(
    stmini_comparator_config_t* config, stmini_comparator_polarity_t value) {
	if (config != NULL)
		config->output_polarity = value;
}

stmini_status_t stmini_comparator_build(
    const stmini_comparator_config_t* config, stmini_comparator_t* driver);
stmini_status_t stmini_comparator_deinit(stmini_comparator_t* driver);
stmini_status_t stmini_comparator_read(const stmini_comparator_t* driver,
                                       stmini_comparator_level_t* level);
/* Change hysteresis and output polarity without releasing the comparator's
 * pins or DAC dependency. The comparator remains enabled; the output can
 * transition immediately. Locked comparators reject changes. */
stmini_status_t stmini_comparator_set_options(
    stmini_comparator_t* driver, stmini_comparator_hysteresis_t hysteresis,
    stmini_comparator_polarity_t polarity);

#endif
