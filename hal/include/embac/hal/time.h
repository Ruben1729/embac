/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_TIME_H
#define EMBAC_HAL_TIME_H

#include "types.h"
/* Install before clock/peripheral initialization. Source must be monotonic,
 * wrap naturally at UINT32_MAX, progress while polling, and survive clock
 * changes. Do not replace it while a driver is live. Driver calls must not
 * recurse here. */
typedef uint32_t (*embac_now_ms_fn)(void* user);
embac_status_t embac_time_set_source(embac_now_ms_fn source, void* user);
uint32_t embac_time_now_ms(void);

#endif
