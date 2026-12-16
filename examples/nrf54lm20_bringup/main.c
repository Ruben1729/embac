/* Standalone nRF54LM20A bring-up firmware demonstrating embac HAL + Tier 1
 * cooperative runtime (loop, timers, PM, tokenized logger) + Tier 3 shell. */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/gpio.h>
#include <embac/hal/time.h>
#include <embac/runtime/log.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/pm.h>
#include <embac/runtime/timer.h>
#include <embac/services/shell.h>

extern volatile uint32_t embac_systick_ms;

static uint32_t systick_now_ms(void* user) {
	(void)user;
	return embac_systick_ms;
}

static void enter_sleep(embac_pm_state_t state, void* user) {
	(void)state;
	(void)user;
	__asm__ volatile("wfi");
}

static embac_loop_t loop;
static embac_loop_item_t loop_storage[16];
static embac_timer_queue_t timers;
static embac_timer_t heartbeat_timer;
static embac_pm_t pm;
static embac_log_t logger;
static uint8_t log_buf[256];
static embac_gpio_output_t status_led;
static bool led_state;
static uint32_t heartbeat_count;

static void on_heartbeat(void* user) {
	(void)user;
	led_state = !led_state;
	++heartbeat_count;
	(void)embac_gpio_output_write(&status_led,
	                              led_state ? EMBAC_GPIO_HIGH : EMBAC_GPIO_LOW);
	EMBAC_LOG1(&logger, EMBAC_LOG_INFO, "heartbeat=%u", heartbeat_count);
}

int main(void) {
	(void)embac_time_set_source(systick_now_ms, NULL);

	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_clocks_with_system_source(&ccfg, EMBAC_CLOCK_SOURCE_INTERNAL);
	(void)embac_clocks_build(&ccfg, &clocks);

	embac_gpio_output_config_t lcfg = embac_gpio_output_config(EMBAC_PIN_P1_10);
	embac_gpio_output_with_initial_level(&lcfg, EMBAC_GPIO_LOW);
	(void)embac_gpio_output_build(&lcfg, &status_led);

	(void)embac_pm_init(&pm, enter_sleep, NULL);
	(void)embac_loop_init(&loop, loop_storage, 16u, embac_pm_idle, &pm);
	(void)embac_timer_queue_init(&timers, &loop);
	(void)embac_log_init(&logger, log_buf, sizeof(log_buf), NULL, NULL);

	EMBAC_LOG0(&logger, EMBAC_LOG_INFO, "embac nrf54lm20a bringup started");
	(void)embac_timer_start_periodic(&timers, &heartbeat_timer, 500u,
	                                 on_heartbeat, NULL);

	for (;;) {
		(void)embac_timer_queue_poll(&timers);
		(void)embac_loop_run_once(&loop);
	}
}
