/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_DAC_H
#define EMBAC_HAL_DAC_H

#include "clocks.h"
typedef enum { EMBAC_DAC_INTERNAL_ONLY } embac_dac_output_route_t;
typedef enum { EMBAC_DAC_TRIGGER_SOFTWARE } embac_dac_trigger_t;
typedef struct {
	embac_dac_channel_instance_t instance;
	uint8_t resolution_bits;
	uint16_t initial_value_raw;
	embac_dac_output_route_t output_route;
	embac_dac_trigger_t trigger;
	uint32_t initialization_timeout_ms;
} embac_dac_channel_config_t;
typedef struct {
	const void* _self;
	embac_dac_channel_instance_t _instance;
	const embac_clocks_t* _clocks;
	uint8_t _resolution_bits;
} embac_dac_channel_t;
static inline embac_dac_channel_config_t embac_dac_channel_config(
    embac_dac_channel_instance_t instance) {
	return (embac_dac_channel_config_t){.instance = instance,
	                                     .resolution_bits = 12u,
	                                     .initialization_timeout_ms = 100u};
}
static inline void embac_dac_channel_with_resolution_bits(
    embac_dac_channel_config_t* config, uint8_t value) {
	if (config != NULL)
		config->resolution_bits = value;
}
static inline void embac_dac_channel_with_initial_value_raw(
    embac_dac_channel_config_t* config, uint16_t value) {
	if (config != NULL)
		config->initial_value_raw = value;
}
static inline void embac_dac_channel_with_output_route(
    embac_dac_channel_config_t* config, embac_dac_output_route_t value) {
	if (config != NULL)
		config->output_route = value;
}
static inline void embac_dac_channel_with_trigger(
    embac_dac_channel_config_t* config, embac_dac_trigger_t value) {
	if (config != NULL)
		config->trigger = value;
}
static inline void embac_dac_channel_with_initialization_timeout_ms(
    embac_dac_channel_config_t* config, uint32_t value) {
	if (config != NULL)
		config->initialization_timeout_ms = value;
}

embac_status_t embac_dac_channel_build(
    const embac_dac_channel_config_t* config, embac_dac_channel_t* driver);
embac_status_t embac_dac_channel_deinit(embac_dac_channel_t* driver);
embac_status_t embac_dac_channel_write_raw(embac_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms);

#endif
