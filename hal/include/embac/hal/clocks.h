/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_CLOCKS_H
#define EMBAC_HAL_CLOCKS_H

#include "types.h"
typedef enum {
	EMBAC_CLOCK_SOURCE_INTERNAL = 0,
	EMBAC_CLOCK_SOURCE_EXTERNAL_CRYSTAL = 1,
	EMBAC_CLOCK_SOURCE_PLL = 2,
	/* STM32-friendly aliases for the portable source identifiers. */
	EMBAC_CLOCK_SOURCE_HSI16 = EMBAC_CLOCK_SOURCE_INTERNAL,
	EMBAC_CLOCK_SOURCE_HSE = EMBAC_CLOCK_SOURCE_EXTERNAL_CRYSTAL,
	EMBAC_CLOCK_SOURCE_WB_PLL64 = EMBAC_CLOCK_SOURCE_PLL
} embac_clock_source_t;
typedef struct {
	embac_clocks_instance_t instance;
	uint32_t hse_crystal_hz, lse_crystal_hz, target_system_hz,
	    startup_timeout_ms;
	uint16_t ahb_divider, apb1_divider, apb2_divider;
	embac_clock_source_t system_source;
} embac_clocks_config_t;
typedef struct embac_clocks {
	const void* _self;
	embac_clocks_config_t _config;
	uint32_t _system_hz, _ahb_hz, _apb1_hz, _apb2_hz;
} embac_clocks_t;
static inline embac_clocks_config_t embac_clocks_config(
    embac_clocks_instance_t instance) {
	return (embac_clocks_config_t){.instance = instance,
	                               .startup_timeout_ms = 1000u,
	                               .ahb_divider = 1u,
	                               .apb1_divider = 1u,
	                               .apb2_divider = 1u,
	                               .system_source = EMBAC_CLOCK_SOURCE_INTERNAL};
}
static inline void embac_clocks_with_hf_crystal_hz(
    embac_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->hse_crystal_hz = value;
}
static inline void embac_clocks_with_lf_crystal_hz(
    embac_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->lse_crystal_hz = value;
}
static inline void embac_clocks_with_target_system_hz(
    embac_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->target_system_hz = value;
}
static inline void embac_clocks_with_hse_crystal_hz(
    embac_clocks_config_t* config, uint32_t value) {
	embac_clocks_with_hf_crystal_hz(config, value);
}
static inline void embac_clocks_with_lse_crystal_hz(
    embac_clocks_config_t* config, uint32_t value) {
	embac_clocks_with_lf_crystal_hz(config, value);
}
static inline void embac_clocks_with_startup_timeout_ms(
    embac_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->startup_timeout_ms = value;
}
static inline void embac_clocks_with_ahb_divider(
    embac_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->ahb_divider = value;
}
static inline void embac_clocks_with_apb1_divider(
    embac_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->apb1_divider = value;
}
static inline void embac_clocks_with_apb2_divider(
    embac_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->apb2_divider = value;
}
static inline void embac_clocks_with_system_source(
    embac_clocks_config_t* config, embac_clock_source_t value) {
	if (config != NULL)
		config->system_source = value;
}

embac_status_t embac_clocks_build(const embac_clocks_config_t* config,
                                    embac_clocks_t* clocks);
embac_status_t embac_clocks_deinit(embac_clocks_t* clocks);
uint32_t embac_clocks_system_hz(const embac_clocks_t* clocks);
uint32_t embac_clocks_ahb_hz(const embac_clocks_t* clocks);
uint32_t embac_clocks_apb1_hz(const embac_clocks_t* clocks);
uint32_t embac_clocks_apb2_hz(const embac_clocks_t* clocks);

#endif
