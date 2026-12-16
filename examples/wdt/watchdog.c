/* C11 watchdog timer example; compile against the selected embac device. */
#include <embac/hal/wdt.h>
#include <stdint.h>

embac_status_t example_wdt_start(embac_wdt_instance_t instance,
                                 uint32_t timeout_ms, embac_wdt_t* wdt) {
	embac_wdt_config_t config = embac_wdt_config(instance);
	embac_wdt_with_timeout_ms(&config, timeout_ms);
	return embac_wdt_build(&config, wdt);
}

embac_status_t example_wdt_kick(embac_wdt_t* wdt) {
	return embac_wdt_feed(wdt);
}
