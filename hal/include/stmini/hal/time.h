/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_TIME_H
#define STMINI_HAL_TIME_H

#include "types.h"
/* Install before clock/peripheral initialization. Source must be monotonic,
 * wrap naturally at UINT32_MAX, progress while polling, and survive clock
 * changes. Do not replace it while a driver is live. Driver calls must not
 * recurse here. */
typedef uint32_t (*stmini_now_ms_fn)(void* user);
stmini_status_t stmini_time_set_source(stmini_now_ms_fn source, void* user);
uint32_t stmini_time_now_ms(void);

#endif
