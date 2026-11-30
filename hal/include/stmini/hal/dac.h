/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_DAC_H
#define STMINI_HAL_DAC_H

#include "clocks.h"
typedef enum { STMINI_DAC_INTERNAL_ONLY } stmini_dac_output_route_t;
typedef enum { STMINI_DAC_TRIGGER_SOFTWARE } stmini_dac_trigger_t;
typedef struct {
	stmini_dac_channel_instance_t instance;
	uint8_t resolution_bits;
	uint16_t initial_value_raw;
	stmini_dac_output_route_t output_route;
	stmini_dac_trigger_t trigger;
	uint32_t initialization_timeout_ms;
} stmini_dac_channel_config_t;
typedef struct {
	const void* _self;
	stmini_dac_channel_instance_t _instance;
	const stmini_clocks_t* _clocks;
	uint8_t _resolution_bits;
} stmini_dac_channel_t;
static inline stmini_dac_channel_config_t stmini_dac_channel_config(
    stmini_dac_channel_instance_t instance) {
	return (stmini_dac_channel_config_t){.instance = instance,
	                                     .resolution_bits = 12u,
	                                     .initialization_timeout_ms = 100u};
}
static inline void stmini_dac_channel_with_resolution_bits(
    stmini_dac_channel_config_t* config, uint8_t value) {
	if (config != NULL)
		config->resolution_bits = value;
}
static inline void stmini_dac_channel_with_initial_value_raw(
    stmini_dac_channel_config_t* config, uint16_t value) {
	if (config != NULL)
		config->initial_value_raw = value;
}
static inline void stmini_dac_channel_with_output_route(
    stmini_dac_channel_config_t* config, stmini_dac_output_route_t value) {
	if (config != NULL)
		config->output_route = value;
}
static inline void stmini_dac_channel_with_trigger(
    stmini_dac_channel_config_t* config, stmini_dac_trigger_t value) {
	if (config != NULL)
		config->trigger = value;
}
static inline void stmini_dac_channel_with_initialization_timeout_ms(
    stmini_dac_channel_config_t* config, uint32_t value) {
	if (config != NULL)
		config->initialization_timeout_ms = value;
}

stmini_status_t stmini_dac_channel_build(
    const stmini_dac_channel_config_t* config, stmini_dac_channel_t* driver);
stmini_status_t stmini_dac_channel_deinit(stmini_dac_channel_t* driver);
stmini_status_t stmini_dac_channel_write_raw(stmini_dac_channel_t* driver,
                                             uint16_t code,
                                             uint32_t timeout_ms);

#endif
