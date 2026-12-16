/* C11 runtime example; cooperative event loop, software timers, and
 * ref-counted power management without an RTOS kernel. */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/time.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/pm.h>
#include <embac/runtime/timer.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
	embac_pm_t pm;
	embac_loop_t loop;
	embac_loop_item_t queue[16];
	embac_timer_queue_t timers;
	embac_timer_t periodic;
	uint32_t ticks;
} example_runtime_app_t;

static void on_periodic_tick(void* user) {
	example_runtime_app_t* app = user;
	++app->ticks;
}

embac_status_t example_runtime_start(example_runtime_app_t* app,
                                     embac_pm_enter_fn enter_sleep,
                                     void* sleep_user, uint32_t period_ms) {
	if (!app)
		return EMBAC_ERROR_INVALID_CONFIGURATION;
	*app = (example_runtime_app_t){0};

	embac_status_t status = embac_pm_init(&app->pm, enter_sleep, sleep_user);
	if (status != EMBAC_OK)
		return status;

	status = embac_loop_init(&app->loop, app->queue, 16u, embac_pm_idle,
	                         &app->pm);
	if (status != EMBAC_OK)
		return status;

	status = embac_timer_queue_init(&app->timers, &app->loop);
	if (status != EMBAC_OK)
		return status;

	return embac_timer_start_periodic(&app->timers, &app->periodic, period_ms,
	                                  on_periodic_tick, app);
}

/* Call from main() superloop; polls timers, drains queued callbacks, and drops
 * into the deepest allowed sleep state when idle. */
uint32_t example_runtime_step(example_runtime_app_t* app) {
	uint32_t next_ms = embac_timer_queue_poll(&app->timers);
	(void)embac_loop_run_once(&app->loop);
	return next_ms;
}

#ifndef EMBAC_EXAMPLES_LIBRARY
static volatile uint32_t app_ticks_ms;
static uint32_t app_now_ms(void* user) {
	(void)user;
	return app_ticks_ms;
}
static void app_enter_sleep(embac_pm_state_t state, void* user) {
	(void)state;
	(void)user;
#if defined(__arm__)
	__asm__ volatile("wfi");
#endif
}

int main(void) {
	static embac_clocks_t clocks;
	static example_runtime_app_t app;

	(void)embac_time_set_source(app_now_ms, NULL);
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	if (embac_clocks_build(&ccfg, &clocks) != EMBAC_OK)
		return 1;

	if (example_runtime_start(&app, app_enter_sleep, NULL, 250u) != EMBAC_OK)
		return 1;

	for (;;) {
		(void)example_runtime_step(&app);
	}
}
#endif
