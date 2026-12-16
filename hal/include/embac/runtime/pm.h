/* Reference-counted sleep / power-state manager.
 * Drivers lock a minimum power state while busy; the idle loop enters the
 * deepest allowed sleep state when no higher lock is held. */
#ifndef EMBAC_RUNTIME_PM_H
#define EMBAC_RUNTIME_PM_H

#include <embac/hal/types.h>

typedef enum {
	EMBAC_PM_ACTIVE = 0,
	EMBAC_PM_IDLE_WFI = 1,
	EMBAC_PM_DEEP_SLEEP = 2
} embac_pm_state_t;

typedef void (*embac_pm_enter_fn)(embac_pm_state_t state, void* user);

typedef struct {
	const void* _self;
	uint16_t _locks[3];
	embac_pm_enter_fn _enter;
	void* _user;
	uint32_t _sleep_count;
} embac_pm_t;

embac_status_t embac_pm_init(embac_pm_t* pm, embac_pm_enter_fn enter,
                             void* user);
embac_status_t embac_pm_lock(embac_pm_t* pm, embac_pm_state_t min_state);
embac_status_t embac_pm_unlock(embac_pm_t* pm, embac_pm_state_t min_state);
embac_pm_state_t embac_pm_allowed_state(const embac_pm_t* pm);
void embac_pm_idle(void* pm_ptr);

#endif
