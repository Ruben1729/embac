#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <embac/device.h>
#include <embac/hal/adc.h>
#include <embac/hal/clocks.h>
#include <embac/hal/flash.h>
#include <embac/hal/pwm.h>
#include <embac/hal/spi.h>
#include <embac/hal/time.h>
#include <embac/hal/wdt.h>
#include <embac/runtime/log.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/panic.h>
#include <embac/runtime/pm.h>
#include <embac/runtime/timer.h>
#include <embac/services/kv.h>
#include <embac/services/shell.h>
#include <stdio.h>
#include <string.h>

#ifdef EMBAC_DEVICE_NRF54LM20A
#include "internal.h"
#endif

static uint32_t fake_now;
static uint32_t now_ms(void* user) {
	(void)user;
	return fake_now;
}

/* --- Runtime test state --- */
static unsigned loop_hits, timer_oneshot_hits, timer_periodic_hits;
static embac_pm_state_t last_sleep_state;
static unsigned sleep_entries;

static void on_loop_item(void* user) {
	unsigned* counter = user;
	++(*counter);
}
static void on_oneshot(void* user) {
	(void)user;
	++timer_oneshot_hits;
}
static void on_periodic(void* user) {
	(void)user;
	++timer_periodic_hits;
}
static void on_sleep(embac_pm_state_t state, void* user) {
	(void)user;
	last_sleep_state = state;
	++sleep_entries;
}

static unsigned panic_hook_calls, panic_reset_calls;
static uint32_t last_panic_reason, last_panic_pc;
static void on_panic_test(const embac_panic_record_t* rec, void* user) {
	(void)user;
	++panic_hook_calls;
	last_panic_reason = rec->reason;
	last_panic_pc = rec->pc;
}
static void on_panic_reset_test(void* user) {
	(void)user;
	++panic_reset_calls;
}

/* --- Log sink --- */
static uint8_t sunk[256];
static size_t sunk_len;
static size_t log_sink(const uint8_t* data, size_t length, void* user) {
	(void)user;
	size_t room = sizeof(sunk) - sunk_len;
	size_t n = length < room ? length : room;
	memcpy(sunk + sunk_len, data, n);
	sunk_len += n;
	return n;
}

/* --- Shell sink & command --- */
static char shell_out[256];
static size_t shell_out_len;
static void shell_write(const char* data, size_t length, void* user) {
	(void)user;
	size_t room = sizeof(shell_out) - 1u - shell_out_len;
	size_t n = length < room ? length : room;
	memcpy(shell_out + shell_out_len, data, n);
	shell_out_len += n;
	shell_out[shell_out_len] = '\0';
}
static int cmd_echo(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)user;
	for (int i = 1; i < argc; ++i) {
		if (i > 1)
			embac_shell_puts(sh, " ");
		embac_shell_puts(sh, argv[i]);
	}
	embac_shell_puts(sh, "\r\n");
	return 0;
}

static unsigned wrap_hits[2], wrap_count;
static void on_wrap_timer(void* user) {
	unsigned id = *(unsigned*)user;
	if (wrap_count < 2u)
		wrap_hits[wrap_count++] = id;
}

#ifdef EMBAC_DEVICE_NRF54LM20A
static void nrf_tier2_poll(void) {
	if (NRF_SPIM21->TASKS_START)
		NRF_SPIM21->EVENTS_END = 1u;
	if (NRF_SAADC->TASKS_START)
		NRF_SAADC->EVENTS_STARTED = 1u;
	if (NRF_SAADC->TASKS_SAMPLE) {
		embac_fake_nrf_saadc_sample = 12345;
		NRF_SAADC->EVENTS_END = 1u;
	}
	if (NRF_SAADC->TASKS_STOP)
		NRF_SAADC->EVENTS_STOPPED = 1u;
}
#endif

int main(void) {
	assert(embac_time_set_source(now_ms, NULL) == EMBAC_OK);

	/* 1. Power manager + Cooperative loop + Timers */
	embac_pm_t pm = {0};
	assert(embac_pm_init(&pm, on_sleep, NULL) == EMBAC_OK);
	assert(embac_pm_allowed_state(&pm) == EMBAC_PM_DEEP_SLEEP);
	assert(embac_pm_lock(&pm, EMBAC_PM_IDLE_WFI) == EMBAC_OK);
	assert(embac_pm_allowed_state(&pm) == EMBAC_PM_IDLE_WFI);
	assert(embac_pm_lock(&pm, EMBAC_PM_ACTIVE) == EMBAC_OK);
	assert(embac_pm_allowed_state(&pm) == EMBAC_PM_ACTIVE);

	embac_loop_t loop = {0};
	embac_loop_item_t items[4];
	assert(embac_loop_init(&loop, items, 3u, NULL, NULL) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	assert(embac_loop_init(&loop, items, 4u, embac_pm_idle, &pm) == EMBAC_OK);
	assert(embac_loop_post(&loop, on_loop_item, &loop_hits) == EMBAC_OK);
	assert(embac_loop_post(&loop, on_loop_item, &loop_hits) == EMBAC_OK);
	assert(embac_loop_pending(&loop) == 2u);
	assert(embac_loop_run_once(&loop) == 2u);
	assert(loop_hits == 2u && sleep_entries == 0u);
	/* Idle while ACTIVE lock held: no sleep entry */
	assert(embac_loop_run_once(&loop) == 0u && sleep_entries == 0u);
	assert(embac_pm_unlock(&pm, EMBAC_PM_ACTIVE) == EMBAC_OK);
	assert(embac_loop_run_once(&loop) == 0u && sleep_entries == 1u &&
	       last_sleep_state == EMBAC_PM_IDLE_WFI);
	assert(embac_pm_unlock(&pm, EMBAC_PM_IDLE_WFI) == EMBAC_OK);
	assert(embac_loop_run_once(&loop) == 0u && sleep_entries == 2u &&
	       last_sleep_state == EMBAC_PM_DEEP_SLEEP);

	embac_timer_queue_t tq = {0};
	embac_timer_t t1 = {0}, t2 = {0};
	assert(embac_timer_queue_init(&tq, &loop) == EMBAC_OK);
	fake_now = 100u;
	assert(embac_timer_start_oneshot(&tq, &t1, 50u, on_oneshot, NULL) ==
	       EMBAC_OK);
	assert(embac_timer_start_periodic(&tq, &t2, 30u, on_periodic, NULL) ==
	       EMBAC_OK);
	assert(embac_timer_queue_poll(&tq) == 30u);
	fake_now = 130u;
	(void)embac_timer_queue_poll(&tq);
	assert(embac_loop_drain(&loop) == 1u && timer_periodic_hits == 1u &&
	       timer_oneshot_hits == 0u);
	fake_now = 160u;
	(void)embac_timer_queue_poll(&tq);
	assert(embac_loop_drain(&loop) == 2u && timer_periodic_hits == 2u &&
	       timer_oneshot_hits == 1u);
	assert(embac_timer_cancel(&tq, &t2) == EMBAC_OK);
	assert(embac_timer_queue_poll(&tq) == UINT32_MAX);

	/* 1b. 32-bit tick wraparound ordering */
	embac_timer_t tw1 = {0}, tw2 = {0};
	unsigned id1 = 1u, id2 = 2u;
	wrap_count = 0u;
	fake_now = 0xFFFFFFF0u;
	assert(embac_timer_start_oneshot(&tq, &tw1, 32u, on_wrap_timer, &id1) ==
	       EMBAC_OK);
	assert(embac_timer_start_oneshot(&tq, &tw2, 16u, on_wrap_timer, &id2) ==
	       EMBAC_OK);
	fake_now = 0xFFFFFFFFu;
	assert(embac_timer_queue_poll(&tq) == 1u && embac_loop_drain(&loop) == 0u);
	fake_now = 0x00000000u;
	assert(embac_timer_queue_poll(&tq) == 16u && embac_loop_drain(&loop) == 1u);
	assert(wrap_count == 1u && wrap_hits[0] == 2u);
	fake_now = 0x00000015u;
	assert(embac_timer_queue_poll(&tq) == UINT32_MAX &&
	       embac_loop_drain(&loop) == 1u);
	assert(wrap_count == 2u && wrap_hits[1] == 1u);

	/* 2. Tokenized binary logger */
	embac_log_t logger = {0};
	uint8_t log_storage[128];
	assert(embac_log_init(&logger, log_storage, sizeof(log_storage), log_sink,
	                      NULL) == EMBAC_OK);
	EMBAC_LOG0(&logger, EMBAC_LOG_INFO, "boot ok");
	EMBAC_LOG2(&logger, EMBAC_LOG_WARN, "temp=%d mv=%u", -5, 3300u);
	size_t flushed = embac_log_flush(&logger);
	assert(flushed == 6u + (6u + 5u + 5u));
	assert(sunk_len == flushed && sunk[0] == EMBAC_LOG_SYNC_BYTE);
	assert(sunk[6] == EMBAC_LOG_SYNC_BYTE && (sunk[7] & 0x0fu) == 2u);

	/* 2b. Fault & Panic recorder (software, Thumb BL/BLX stack walk, Cortex-M
	 * exception frame, stacking-error guard, paginated warm-reset read) */
	uint16_t fake_code[16] = {0};
	/* Place a 32-bit Thumb BL at index 2..3 (return address at &fake_code[4]|1)
	 * and a 16-bit Thumb BLX r0 (0x4780) at index 7 (return at &fake_code[8]|1)
	 */
	fake_code[2] = 0xf000u;
	fake_code[3] = 0xd001u;
	fake_code[7] = 0x4780u;
	uintptr_t ret_bl = ((uintptr_t)&fake_code[4]) | 1u;
	uintptr_t ret_blx = ((uintptr_t)&fake_code[8]) | 1u;

	/* Synthetic 32-bit Cortex-M exception frame + caller stack */
	uint32_t fake_stack[32] = {0};
	fake_stack[5] = 0x08001235u; /* stacked LR */
	fake_stack[6] = 0x08004560u; /* stacked PC */
	fake_stack[7] = 0x61000000u; /* stacked xPSR */
	embac_panic_config_t pcfg_panic = {
	    .code_start = (uintptr_t)&fake_code[0],
	    .code_end = (uintptr_t)&fake_code[16],
	    .stack_start = (uintptr_t)&fake_stack[0],
	    .stack_end = (uintptr_t)&fake_stack[32],
	    .on_panic = on_panic_test,
	    .reset = on_panic_reset_test};
	embac_panic_configure(&pcfg_panic);

	/* Basic Cortex-M exception frame (exc_return bit 4 set = 8-word frame) */
	embac_panic_test_scb = (embac_panic_test_scb_t){
	    .ipsr = 3u,
	    .cfsr = (1u << 15u) | (1u << 9u),
	    .hfsr = 0x40000000u,
	    .bfar = 0xdeadbeefu,
	    .sfsr = (1u << 6u) | 1u,
	    .sfar = 0x50001000u};
	embac_panic_exception((uintptr_t)&fake_stack[0], 0xfffffff9u);
	assert(embac_panic_valid());
	assert(panic_hook_calls == 1u && panic_reset_calls == 1u);
	assert(last_panic_reason == EMBAC_PANIC_EXCEPTION &&
	       last_panic_pc == 0x08004560u);
	assert(embac_panic_record()->frame_valid == 1u &&
	       embac_panic_record()->bfar == 0xdeadbeefu &&
	       embac_panic_record()->mmfar == 0u &&
	       embac_panic_record()->sfsr == ((1u << 6u) | 1u) &&
	       embac_panic_record()->sfar == 0x50001000u);

	/* Paginated warm-reset readout matches the committed record */
	uint32_t page0[EMBAC_PANIC_PAGE_WORDS] = {0};
	assert(embac_panic_read_page(0u, page0));
	assert(page0[0] == EMBAC_PANIC_MAGIC && page0[1] == EMBAC_PANIC_VERSION &&
	       page0[2] == EMBAC_PANIC_EXCEPTION);
	assert(!embac_panic_read_page(EMBAC_PANIC_PAGE_COUNT, page0));

	/* Stacking error prevents reading corrupt frame_sp */
	embac_panic_test_scb.cfsr = (1u << 12u); /* STKERR */
	embac_panic_exception((uintptr_t)&fake_stack[0], 0xfffffff9u);
	assert(embac_panic_record()->frame_valid == 0u);

	/* Software panic with custom user reason */
	embac_panic_test_scb = (embac_panic_test_scb_t){0};
	embac_panic_software(EMBAC_PANIC_USER_BASE + 7u, 42u,
	                     (uintptr_t)&fake_stack[0], (uint32_t)ret_bl);
	assert(embac_panic_valid() &&
	       embac_panic_record()->reason == EMBAC_PANIC_USER_BASE + 7u &&
	       embac_panic_record()->detail == 42u &&
	       embac_panic_record()->trace_count >= 1u);
	(void)ret_blx;
	embac_panic_clear();
	assert(!embac_panic_valid());

	/* 3. Shell CLI */
	embac_shell_cmd_t cmds[] = {
	    {.name = "echo", .help = "repeat args", .handler = cmd_echo}};
	embac_shell_t sh = {0};
	char line_buf[64];
	assert(embac_shell_init(&sh, cmds, 1u, line_buf, sizeof(line_buf),
	                        shell_write, NULL) == EMBAC_OK);
	const char* input = "echo hi\x7f" "ello world\nhelp\n";
	assert(embac_shell_feed_bytes(&sh, input, strlen(input)) == EMBAC_OK);
	assert(strstr(shell_out, "hello world\r\n") != NULL);
	assert(strstr(shell_out, "echo - repeat args\r\n") != NULL);

#ifdef EMBAC_DEVICE_NRF54LM20A
	/* 4. Tier 2 nRF54LM20A peripherals + Tier 3 KV store over RRAM */
	embac_nrf_test_reset();
	embac_nrf_test_poll_hook = nrf_tier2_poll;
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	assert(embac_clocks_build(&ccfg, &clocks) == EMBAC_OK);

	/* SPIM21 transfer */
	embac_spi_controller_t spi = {0};
	embac_spi_controller_config_t scfg =
	    embac_spi_controller_config(EMBAC_SPIM21);
	embac_spi_controller_with_clocks(&scfg, &clocks);
	embac_spi_controller_with_sck_pin(&scfg, EMBAC_PIN_P1_00);
	embac_spi_controller_with_mosi_pin(&scfg, EMBAC_PIN_P1_01);
	embac_spi_controller_with_miso_pin(&scfg, EMBAC_PIN_P1_02);
	embac_spi_controller_with_mode(&scfg, EMBAC_SPI_MODE_3);
	assert(embac_spi_controller_build(&scfg, &spi) == EMBAC_OK);
	embac_adc_config_t acfg_busy = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg_busy, &clocks);
	embac_adc_with_pin(&acfg_busy, EMBAC_PIN_P1_04);
	assert(embac_adc_build(&acfg_busy, (embac_adc_t*)(void*)&spi) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	uint8_t tx[4] = {1u, 2u, 3u, 4u}, rx[4] = {0};
	assert(embac_spi_controller_transfer(&spi, tx, rx, 4u, 10u) == EMBAC_OK);
	assert(embac_spi_controller_deinit(&spi) == EMBAC_OK);

	/* PWM20 */
	embac_pwm_t pwm = {0};
	embac_pwm_config_t pcfg = embac_pwm_config(EMBAC_PWM20);
	embac_pwm_with_clocks(&pcfg, &clocks);
	embac_pwm_with_pin(&pcfg, EMBAC_PIN_P1_03);
	embac_pwm_with_frequency_hz(&pcfg, 1000u);
	embac_pwm_with_duty_permille(&pcfg, 500u);
	assert(embac_pwm_build(&pcfg, &pwm) == EMBAC_OK);
	assert(embac_adc_build(&acfg_busy, (embac_adc_t*)(void*)&pwm) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	assert(pwm._seq_duty == (0x8000u | 500u));
	assert(NRF_PWM20->DMA.SEQ[0].MAXCNT == sizeof(uint16_t));
	assert(embac_pwm_set_duty_permille(&pwm, 250u) == EMBAC_OK);
	assert(pwm._seq_duty == (0x8000u | 250u));
	assert(embac_pwm_deinit(&pwm) == EMBAC_OK);

	/* SAADC 14-bit */
	embac_adc_t adc = {0};
	embac_adc_config_t acfg = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg, &clocks);
	embac_adc_with_pin(&acfg, EMBAC_PIN_P1_04);
	embac_adc_with_resolution_bits(&acfg, 14u);
	assert(embac_adc_build(&acfg, &adc) == EMBAC_OK);
	embac_flash_config_t fcfg = embac_flash_config(EMBAC_RRAM);
	assert(embac_flash_build(&fcfg, (embac_flash_t*)(void*)&adc) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	uint16_t raw = 0u;
	assert(embac_adc_read_raw(&adc, &raw, 10u) == EMBAC_OK && raw == 12345u);
	assert(embac_adc_deinit(&adc) == EMBAC_OK);

	/* WDT30 */
	embac_wdt_t wdt = {0};
	embac_wdt_config_t wcfg = embac_wdt_config(EMBAC_WDT30);
	embac_wdt_with_timeout_ms(&wcfg, 5000u);
	assert(embac_wdt_build(&wcfg, &wdt) == EMBAC_OK);
	assert(embac_wdt_feed(&wdt) == EMBAC_OK &&
	       NRF_WDT30->RR[0] == WDT_RR_RR_Reload);

	/* RRAM Flash + Wear-leveled KV store + Compaction */
	embac_flash_t flash = {0};
	assert(embac_flash_build(&fcfg, (embac_flash_t*)(void*)&wdt) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	assert(embac_flash_build(&fcfg, &flash) == EMBAC_OK);
	assert(embac_adc_build(&acfg_busy, (embac_adc_t*)(void*)&flash) ==
	       EMBAC_ERROR_RESOURCE_BUSY);
	embac_kv_t kv = {0};
	assert(embac_kv_init(&kv, &flash, 0u, 8192u) == EMBAC_OK);

	const char* v1 = "alpha";
	const char* v2 = "beta-updated";
	assert(embac_kv_set(&kv, 1u, v1, strlen(v1)) == EMBAC_OK);
	assert(embac_kv_set(&kv, 2u, "keep", 4u) == EMBAC_OK);
	/* Force compaction by overwriting key 1 many times */
	for (unsigned i = 0; i < 160u; ++i)
		assert(embac_kv_set(&kv, 1u, v2, strlen(v2)) == EMBAC_OK);

	char read_buf[32] = {0};
	size_t actual = 0u;
	assert(embac_kv_get(&kv, 1u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_OK);
	assert(actual == strlen(v2) && memcmp(read_buf, v2, actual) == 0);
	assert(embac_kv_get(&kv, 2u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_OK);
	assert(actual == 4u && memcmp(read_buf, "keep", 4u) == 0);
	assert(embac_kv_delete(&kv, 2u) == EMBAC_OK);
	assert(embac_kv_get(&kv, 2u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_ERROR_NOT_INITIALIZED);

	/* 5. KV torn-write & CRC32 bit-flip resilience */
	embac_kv_t kv2 = {0};
	assert(embac_kv_init(&kv2, &flash, 8192u, 8192u) == EMBAC_OK);
	assert(embac_kv_set(&kv2, 0x10u, "v1", 2u) == EMBAC_OK);
	assert(embac_kv_set(&kv2, 0x10u, "v2", 2u) == EMBAC_OK);
	size_t corrupt_off =
	    kv2._base + (size_t)kv2._active_bank * kv2._bank_size +
	    kv2._write_cursor - 4u;
	embac_fake_nrf_rram_mem[corrupt_off] ^= 0x01u;
	assert(embac_kv_get(&kv2, 0x10u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_OK);
	assert(actual == 2u && memcmp(read_buf, "v1", 2u) == 0);

	size_t tail_off = kv2._base + (size_t)kv2._active_bank * kv2._bank_size +
	                  kv2._write_cursor;
	embac_fake_nrf_rram_mem[tail_off + 0u] = 0x45u;
	embac_fake_nrf_rram_mem[tail_off + 1u] = 0x4Bu;
	embac_fake_nrf_rram_mem[tail_off + 2u] = 0xAAu;
	embac_fake_nrf_rram_mem[tail_off + 3u] = 0x55u;
	memset(&kv2, 0, sizeof(kv2));
	assert(embac_kv_init(&kv2, &flash, 8192u, 8192u) == EMBAC_OK);
	assert(kv2._base + (size_t)kv2._active_bank * kv2._bank_size +
	           kv2._write_cursor ==
	       tail_off);
	assert(embac_kv_get(&kv2, 0x10u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_OK);
	assert(actual == 2u && memcmp(read_buf, "v1", 2u) == 0);
	assert(embac_kv_set(&kv2, 0x10u, "v3", 2u) == EMBAC_OK);
	assert(embac_kv_get(&kv2, 0x10u, read_buf, sizeof(read_buf), &actual) ==
	       EMBAC_OK);
	assert(actual == 2u && memcmp(read_buf, "v3", 2u) == 0);

	assert(embac_flash_deinit(&flash) == EMBAC_OK);
	assert(embac_clocks_deinit(&clocks) == EMBAC_OK);
#endif

	puts("Runtime & services tests passed");
	return 0;
}
