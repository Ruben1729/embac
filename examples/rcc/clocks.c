/* C11 peripheral example; compile against the selected embac device. */
#include <embac/hal/clocks.h>
#include <stdint.h>

embac_status_t example_clocks_open(embac_clocks_instance_t instance,
                                   uint32_t hf_crystal_hz,
                                   uint32_t lf_crystal_hz,
                                   embac_clock_source_t system_source,
                                   uint32_t startup_timeout_ms,
                                   embac_clocks_t* clocks) {
	embac_clocks_config_t config = embac_clocks_config(instance);
	embac_clocks_with_hf_crystal_hz(&config, hf_crystal_hz);
	embac_clocks_with_lf_crystal_hz(&config, lf_crystal_hz);
	embac_clocks_with_system_source(&config, system_source);
	embac_clocks_with_ahb_divider(&config, 1u);
	embac_clocks_with_apb1_divider(&config, 1u);
	embac_clocks_with_apb2_divider(&config, 1u);
	embac_clocks_with_startup_timeout_ms(&config, startup_timeout_ms);
	return embac_clocks_build(&config, clocks);
}

embac_status_t example_clocks_open_target_hz(
    embac_clocks_instance_t instance, uint32_t hf_crystal_hz,
    uint32_t lf_crystal_hz, uint32_t target_system_hz,
    embac_clock_source_t system_source, uint32_t startup_timeout_ms,
    embac_clocks_t* clocks) {
	embac_clocks_config_t config = embac_clocks_config(instance);
	embac_clocks_with_hf_crystal_hz(&config, hf_crystal_hz);
	embac_clocks_with_lf_crystal_hz(&config, lf_crystal_hz);
	embac_clocks_with_target_system_hz(&config, target_system_hz);
	embac_clocks_with_system_source(&config, system_source);
	embac_clocks_with_startup_timeout_ms(&config, startup_timeout_ms);
	return embac_clocks_build(&config, clocks);
}
