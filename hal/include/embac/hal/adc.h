/* embac: C11 single-shot ADC interface. */
#ifndef EMBAC_HAL_ADC_H
#define EMBAC_HAL_ADC_H

#include "gpio.h"

typedef struct {
	embac_adc_instance_t instance;
	const embac_clocks_t* clocks;
	embac_pin_t pin;
	uint8_t resolution_bits; /* 8, 10, 12, or 14 (device-dependent) */
} embac_adc_config_t;

typedef struct {
	const void* _self;
	embac_adc_instance_t _instance;
	const embac_clocks_t* _clocks;
	embac_pin_t _pin;
	uint8_t _resolution_bits;
} embac_adc_t;

static inline embac_adc_config_t embac_adc_config(
    embac_adc_instance_t instance) {
	return (embac_adc_config_t){.instance = instance,
	                            .pin = EMBAC_PIN_NONE,
	                            .resolution_bits = 12u};
}
static inline void embac_adc_with_clocks(embac_adc_config_t* config,
                                         const embac_clocks_t* value) {
	if (config)
		config->clocks = value;
}
static inline void embac_adc_with_pin(embac_adc_config_t* config,
                                      embac_pin_t value) {
	if (config)
		config->pin = value;
}
static inline void embac_adc_with_resolution_bits(embac_adc_config_t* config,
                                                  uint8_t value) {
	if (config)
		config->resolution_bits = value;
}

embac_status_t embac_adc_build(const embac_adc_config_t* config,
                               embac_adc_t* driver);
embac_status_t embac_adc_deinit(embac_adc_t* driver);
embac_status_t embac_adc_read_raw(embac_adc_t* driver, uint16_t* raw,
                                  uint32_t timeout_ms);

#endif
