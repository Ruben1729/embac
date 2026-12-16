#include <embac/runtime/pm.h>

static bool valid(const embac_pm_t* pm) { return pm && pm->_self == pm; }

embac_status_t embac_pm_init(embac_pm_t* pm, embac_pm_enter_fn enter,
                             void* user) {
	if (!pm)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*pm = (embac_pm_t){._self = pm, ._enter = enter, ._user = user};
	return EMBAC_OK;
}

embac_status_t embac_pm_lock(embac_pm_t* pm, embac_pm_state_t min_state) {
	if (!valid(pm))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if ((unsigned)min_state > (unsigned)EMBAC_PM_DEEP_SLEEP)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (pm->_locks[min_state] == UINT16_MAX)
		return EMBAC_ERROR_OVERFLOW;
	++pm->_locks[min_state];
	return EMBAC_OK;
}

embac_status_t embac_pm_unlock(embac_pm_t* pm, embac_pm_state_t min_state) {
	if (!valid(pm))
		return EMBAC_ERROR_NOT_INITIALIZED;
	if ((unsigned)min_state > (unsigned)EMBAC_PM_DEEP_SLEEP)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	if (pm->_locks[min_state] == 0u)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	--pm->_locks[min_state];
	return EMBAC_OK;
}

embac_pm_state_t embac_pm_allowed_state(const embac_pm_t* pm) {
	if (!valid(pm))
		return EMBAC_PM_ACTIVE;
	if (pm->_locks[EMBAC_PM_ACTIVE] > 0u)
		return EMBAC_PM_ACTIVE;
	if (pm->_locks[EMBAC_PM_IDLE_WFI] > 0u)
		return EMBAC_PM_IDLE_WFI;
	return EMBAC_PM_DEEP_SLEEP;
}

void embac_pm_idle(void* pm_ptr) {
	embac_pm_t* pm = pm_ptr;
	if (!valid(pm))
		return;
	embac_pm_state_t state = embac_pm_allowed_state(pm);
	if (state == EMBAC_PM_ACTIVE)
		return;
	++pm->_sleep_count;
	if (pm->_enter)
		pm->_enter(state, pm->_user);
}
