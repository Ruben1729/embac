/* C11 peripheral example; compile against the selected stmini device. */
#include <stdint.h>
#include <stmini/hal/clocks.h>

stmini_status_t example_clocks_open(stmini_rcc_instance_t instance,
                                    uint32_t hse_crystal_hz,
                                    uint32_t lse_crystal_hz,
                                    stmini_clock_source_t system_source,
                                    uint32_t startup_timeout_ms,
                                    stmini_clocks_t* clocks) {
	stmini_clocks_config_t config = stmini_clocks_config(instance);
	stmini_clocks_with_hse_crystal_hz(&config, hse_crystal_hz);
	stmini_clocks_with_lse_crystal_hz(&config, lse_crystal_hz);
	stmini_clocks_with_system_source(&config, system_source);
	stmini_clocks_with_ahb_divider(&config, 1u);
	stmini_clocks_with_apb1_divider(&config, 1u);
	stmini_clocks_with_apb2_divider(&config, 1u);
	stmini_clocks_with_startup_timeout_ms(&config, startup_timeout_ms);
	return stmini_clocks_build(&config, clocks);
}
