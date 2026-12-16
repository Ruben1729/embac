/* Zero-wire on-target HIL validation suite:
 *   Test 0: Clocks + monotonic SysTick progression
 *   Test 1: Cooperative loop + 20 ms real timer + WFI power manager
 *   Test 2: Tokenized binary logger frame encoding
 *   Test 3: Freestanding CLI shell command execution
 *   Test 4: GPIO output ownership & toggle
 *   Test 5: Warm-reset panic throw -> SYSRESETREQ -> post-mortem verification
 */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/gpio.h>
#include <embac/hal/time.h>
#include <embac/runtime/log.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/panic.h>
#include <embac/runtime/pm.h>
#include <embac/runtime/timer.h>
#include <embac/services/shell.h>

#include "../boards/nrf54lm20_dk.h"
#include "../common/hil_runner.h"

#define HIL_PANIC_REASON (EMBAC_PANIC_USER_BASE + 0x42u)
#define HIL_PANIC_DETAIL 0xCAFEu

static volatile bool timer_fired;
static void on_hil_timer(void* user) {
	(void)user;
	timer_fired = true;
}

static void on_hil_sleep(embac_pm_state_t state, void* user) {
	(void)state;
	(void)user;
	/* Note: nRF54L gates SysTick during WFI; use GRTC for WFI wakeup. */
#if defined(__arm__)
	__asm__ volatile("nop");
#endif
}

static char shell_capture[32];
static size_t shell_capture_len;
static void on_hil_shell_write(const char* data, size_t length, void* user) {
	(void)user;
	for (size_t i = 0; i < length && shell_capture_len + 1u < sizeof(shell_capture);
	     ++i)
		shell_capture[shell_capture_len++] = data[i];
	shell_capture[shell_capture_len] = '\0';
}
static int on_hil_ping(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)argc;
	(void)argv;
	(void)user;
	embac_shell_puts(sh, "pong");
	return 0;
}

void embac_hil_run_internal_suite(uintptr_t code_start, uintptr_t code_end,
                                  uintptr_t stack_start, uintptr_t stack_end,
                                  bool enable_panic_reboot_test) {
	static embac_log_t logger;
	static uint8_t log_storage[256];
	(void)embac_log_init(&logger, log_storage, sizeof(log_storage), NULL, NULL);

	embac_panic_config_t pcfg = {.code_start = code_start,
	                             .code_end = code_end,
	                             .stack_start = stack_start,
	                             .stack_end = stack_end};
	embac_panic_configure(&pcfg);

	bool recovered_panic = embac_panic_valid();
	embac_panic_record_t prev = {0};
	if (recovered_panic) {
		uint32_t* dst = (uint32_t*)&prev;
		for (uint8_t p = 0; p < EMBAC_PANIC_PAGE_COUNT; ++p)
			(void)embac_panic_read_page(p, &dst[p * EMBAC_PANIC_PAGE_WORDS]);
		embac_panic_clear();
	}

	embac_hil_begin(&logger);

	/* Test 0: Clocks + SysTick advances */
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_status_t st = embac_clocks_build(&ccfg, &clocks);
	uint32_t t0 = embac_time_now_ms();
	uint32_t spins = 0u;
	while (embac_time_now_ms() == t0 && spins < 500000u)
		++spins;
	bool clk_ok = st == EMBAC_OK && embac_clocks_system_hz(&clocks) == 64000000u &&
	              embac_time_now_ms() != t0;
	embac_hil_record(0u, clk_ok, (uint32_t)st);

	/* Test 1: Loop + Timer (20 ms) + PM WFI */
	embac_pm_t pm = {0};
	embac_loop_t loop = {0};
	embac_loop_item_t items[8];
	embac_timer_queue_t tq = {0};
	embac_timer_t tmr = {0};
	timer_fired = false;
	bool rt_ok = embac_pm_init(&pm, on_hil_sleep, NULL) == EMBAC_OK &&
	             embac_loop_init(&loop, items, 8u, embac_pm_idle, &pm) ==
	                 EMBAC_OK &&
	             embac_timer_queue_init(&tq, &loop) == EMBAC_OK &&
	             embac_timer_start_oneshot(&tq, &tmr, 20u, on_hil_timer, NULL) ==
	                 EMBAC_OK;
	uint32_t start = embac_time_now_ms();
	while (rt_ok && !timer_fired && (uint32_t)(embac_time_now_ms() - start) < 200u) {
		(void)embac_timer_queue_poll(&tq);
		(void)embac_loop_run_once(&loop);
	}
	embac_hil_record(1u, rt_ok && timer_fired, timer_fired ? 0u : 2u);

	/* Test 2: Tokenized binary logger */
	uint8_t dump[32] = {0};
	embac_log_t test_log = {0};
	uint8_t test_log_buf[64];
	bool log_ok =
	    embac_log_init(&test_log, test_log_buf, sizeof(test_log_buf), NULL,
	                   NULL) == EMBAC_OK;
	EMBAC_LOG1(&test_log, EMBAC_LOG_INFO, "hil_check=%u", 7u);
	size_t n = embac_log_read(&test_log, dump, sizeof(dump));
	log_ok = log_ok && n == 11u && dump[0] == EMBAC_LOG_SYNC_BYTE;
	embac_hil_record(2u, log_ok, (uint32_t)n);

	/* Test 3: Freestanding CLI shell */
	embac_shell_cmd_t cmds[1] = {
	    {.name = "ping", .help = "hil ping", .handler = on_hil_ping}};
	embac_shell_t sh = {0};
	char line[32];
	shell_capture_len = 0u;
	bool sh_ok = embac_shell_init(&sh, cmds, 1u, line, sizeof(line),
	                              on_hil_shell_write, NULL) == EMBAC_OK &&
	             embac_shell_feed_bytes(&sh, "ping\n", 5u) == EMBAC_OK &&
	             shell_capture_len == 4u && shell_capture[0] == 'p' &&
	             shell_capture[3] == 'g';
	embac_hil_record(3u, sh_ok, (uint32_t)shell_capture_len);

	/* Test 4: GPIO output */
	embac_gpio_output_t led = {0};
	embac_gpio_output_config_t lcfg = embac_gpio_output_config(HIL_LED_PIN);
	bool gpio_ok =
	    embac_gpio_output_build(&lcfg, &led) == EMBAC_OK &&
	    embac_gpio_output_write(&led, EMBAC_GPIO_HIGH) == EMBAC_OK &&
	    embac_gpio_output_write(&led, EMBAC_GPIO_LOW) == EMBAC_OK &&
	    embac_gpio_output_deinit(&led) == EMBAC_OK;
	embac_hil_record(4u, gpio_ok, gpio_ok ? 0u : 4u);

	/* Test 5: Warm-reset panic recovery */
	if (enable_panic_reboot_test) {
		if (!recovered_panic) {
			g_embac_hil_report.status = EMBAC_HIL_REBOOTING_FOR_PANIC;
			embac_panic(HIL_PANIC_REASON, HIL_PANIC_DETAIL);
		}
		bool panic_ok = prev.magic == EMBAC_PANIC_MAGIC &&
		                prev.reason == HIL_PANIC_REASON &&
		                prev.detail == HIL_PANIC_DETAIL &&
		                prev.trace_count >= 1u;
		embac_hil_record(5u, panic_ok, prev.reason);
	}

	(void)embac_clocks_deinit(&clocks);
	embac_hil_finish();
}
