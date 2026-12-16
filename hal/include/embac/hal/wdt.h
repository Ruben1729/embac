/* embac: C11 watchdog timer interface. */
#ifndef EMBAC_HAL_WDT_H
#define EMBAC_HAL_WDT_H

#include "clocks.h"

typedef struct {
	embac_wdt_instance_t instance;
	uint32_t timeout_ms;
} embac_wdt_config_t;

typedef struct {
	const void* _self;
	embac_wdt_instance_t _instance;
	uint32_t _timeout_ms;
} embac_wdt_t;

static inline embac_wdt_config_t embac_wdt_config(
    embac_wdt_instance_t instance) {
	return (embac_wdt_config_t){.instance = instance, .timeout_ms = 2000u};
}
static inline void embac_wdt_with_timeout_ms(embac_wdt_config_t* config,
                                             uint32_t value) {
	if (config)
		config->timeout_ms = value;
}

embac_status_t embac_wdt_build(const embac_wdt_config_t* config,
                               embac_wdt_t* driver);
embac_status_t embac_wdt_feed(embac_wdt_t* driver);

#endif
