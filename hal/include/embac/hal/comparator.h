/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_COMPARATOR_H
#define EMBAC_HAL_COMPARATOR_H

#include "dac.h"
#include "gpio.h"
typedef enum {
	EMBAC_COMPARATOR_HYSTERESIS_NONE,
	EMBAC_COMPARATOR_HYSTERESIS_10MV,
	EMBAC_COMPARATOR_HYSTERESIS_20MV,
	EMBAC_COMPARATOR_HYSTERESIS_30MV,
	EMBAC_COMPARATOR_HYSTERESIS_40MV,
	EMBAC_COMPARATOR_HYSTERESIS_50MV,
	EMBAC_COMPARATOR_HYSTERESIS_60MV,
	EMBAC_COMPARATOR_HYSTERESIS_70MV
} embac_comparator_hysteresis_t;
typedef enum {
	EMBAC_COMPARATOR_NON_INVERTED,
	EMBAC_COMPARATOR_INVERTED
} embac_comparator_polarity_t;
typedef enum {
	EMBAC_COMPARATOR_LOW,
	EMBAC_COMPARATOR_HIGH
} embac_comparator_level_t;
typedef struct {
	embac_comparator_instance_t instance;
	embac_pin_t positive_pin, output_pin;
	const embac_dac_channel_t* negative_dac;
	embac_comparator_hysteresis_t hysteresis;
	embac_comparator_polarity_t output_polarity;
} embac_comparator_config_t;
typedef struct {
	const void* _self;
	embac_comparator_instance_t _instance;
	const embac_clocks_t* _clocks;
	const embac_dac_channel_t* _reference;
	embac_pin_t _positive_pin, _output_pin;
} embac_comparator_t;
static inline embac_comparator_config_t embac_comparator_config(
    embac_comparator_instance_t instance) {
	return (embac_comparator_config_t){.instance = instance,
	                                    .positive_pin = EMBAC_PIN_NONE,
	                                    .output_pin = EMBAC_PIN_NONE};
}
static inline void embac_comparator_with_positive_pin(
    embac_comparator_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->positive_pin = value;
}
static inline void embac_comparator_with_output_pin(
    embac_comparator_config_t* config, embac_pin_t value) {
	if (config != NULL)
		config->output_pin = value;
}
static inline void embac_comparator_with_negative_dac(
    embac_comparator_config_t* config, const embac_dac_channel_t* value) {
	if (config != NULL)
		config->negative_dac = value;
}
static inline void embac_comparator_with_hysteresis(
    embac_comparator_config_t* config, embac_comparator_hysteresis_t value) {
	if (config != NULL)
		config->hysteresis = value;
}
static inline void embac_comparator_with_output_polarity(
    embac_comparator_config_t* config, embac_comparator_polarity_t value) {
	if (config != NULL)
		config->output_polarity = value;
}

embac_status_t embac_comparator_build(
    const embac_comparator_config_t* config, embac_comparator_t* driver);
embac_status_t embac_comparator_deinit(embac_comparator_t* driver);
embac_status_t embac_comparator_read(const embac_comparator_t* driver,
                                       embac_comparator_level_t* level);
/* Change hysteresis and output polarity without releasing the comparator's
 * pins or DAC dependency. The comparator remains enabled; the output can
 * transition immediately. Locked comparators reject changes. */
embac_status_t embac_comparator_set_options(
    embac_comparator_t* driver, embac_comparator_hysteresis_t hysteresis,
    embac_comparator_polarity_t polarity);

#endif
