/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_CLOCKS_H
#define STMINI_HAL_CLOCKS_H

#include "types.h"
typedef enum {
	STMINI_CLOCK_SOURCE_HSI16,
	STMINI_CLOCK_SOURCE_HSE,
	STMINI_CLOCK_SOURCE_WB_PLL64 /* WB only: 32 MHz HSE / 2 * 8 / 2 */
} stmini_clock_source_t;
typedef struct {
	stmini_rcc_instance_t instance;
	uint32_t hse_crystal_hz, lse_crystal_hz, startup_timeout_ms;
	uint16_t ahb_divider, apb1_divider, apb2_divider;
	stmini_clock_source_t system_source;
} stmini_clocks_config_t;
typedef struct stmini_clocks {
	const void* _self;
	stmini_clocks_config_t _config;
	uint32_t _system_hz, _ahb_hz, _apb1_hz, _apb2_hz;
} stmini_clocks_t;
static inline stmini_clocks_config_t stmini_clocks_config(
    stmini_rcc_instance_t instance) {
	return (stmini_clocks_config_t){.instance = instance,
	                                .startup_timeout_ms = 1000u,
	                                .ahb_divider = 1u,
	                                .apb1_divider = 1u,
	                                .apb2_divider = 1u,
	                                .system_source = STMINI_CLOCK_SOURCE_HSI16};
}
static inline void stmini_clocks_with_hse_crystal_hz(
    stmini_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->hse_crystal_hz = value;
}
static inline void stmini_clocks_with_lse_crystal_hz(
    stmini_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->lse_crystal_hz = value;
}
static inline void stmini_clocks_with_startup_timeout_ms(
    stmini_clocks_config_t* config, uint32_t value) {
	if (config != NULL)
		config->startup_timeout_ms = value;
}
static inline void stmini_clocks_with_ahb_divider(
    stmini_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->ahb_divider = value;
}
static inline void stmini_clocks_with_apb1_divider(
    stmini_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->apb1_divider = value;
}
static inline void stmini_clocks_with_apb2_divider(
    stmini_clocks_config_t* config, uint16_t value) {
	if (config != NULL)
		config->apb2_divider = value;
}
static inline void stmini_clocks_with_system_source(
    stmini_clocks_config_t* config, stmini_clock_source_t value) {
	if (config != NULL)
		config->system_source = value;
}

stmini_status_t stmini_clocks_build(const stmini_clocks_config_t* config,
                                    stmini_clocks_t* clocks);
stmini_status_t stmini_clocks_deinit(stmini_clocks_t* clocks);
uint32_t stmini_clocks_system_hz(const stmini_clocks_t* clocks);
uint32_t stmini_clocks_ahb_hz(const stmini_clocks_t* clocks);
uint32_t stmini_clocks_apb1_hz(const stmini_clocks_t* clocks);
uint32_t stmini_clocks_apb2_hz(const stmini_clocks_t* clocks);

#endif
