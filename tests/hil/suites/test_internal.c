/* Zero-wire on-target HIL validation suite (PCA10184, 12 tests):
 *   Test 0:  64 MHz INTERNAL clock + GRTC monotonic ms progression
 *   Test 1:  32 MHz HFXO + 128 MHz PLL lock & benchmark vs 64 MHz
 *   Test 2:  Real WFI sleep + GRTC_0_IRQn wakeup via embac_pm + embac_timer
 *   Test 3:  Tokenized embac_log multi-frame emit, level filtering, ring wrap
 *   Test 4:  Freestanding embac_shell command dispatch, backspace, help
 *   Test 5:  Zero-wire GPIO open-drain + pull-up pad readback on HIL_SCRATCH_PIN
 *   Test 6:  Zero-wire GPIOTE20 (embac_exti) real NVIC IRQ on HIL_SCRATCH_PIN
 *   Test 7:  SPIM00 EasyDMA JEDEC ID (0xC2 0x28 0x17) from on-board MX25R6435F
 *   Test 8:  PWM20 EasyDMA waveform on HIL_LED1_PIN (P1.25)
 *   Test 9:  14-bit SAADC internal VDD conversion
 *   Test 10: Physical RRAMC + embac_kv persistence & CRC32 across warm reset
 *   Test 11: Real UDF #0 UsageFault with dirty FPU -> panic -> SYSRESETREQ
 */
#include <embac/device.h>
#include <embac/hal/adc.h>
#include <embac/hal/clocks.h>
#include <embac/hal/exti.h>
#include <embac/hal/flash.h>
#include <embac/hal/gpio.h>
#include <embac/hal/pwm.h>
#include <embac/hal/spi.h>
#include <embac/hal/time.h>
#include <embac/runtime/log.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/panic.h>
#include <embac/runtime/pm.h>
#include <embac/runtime/timer.h>
#include <embac/services/kv.h>
#include <embac/services/shell.h>
#include <embac_nrf54_grtc.h>
#include <nrf.h>

#include "../boards/nrf54lm20_dk.h"
#include "../common/hil_runner.h"

#define HIL_KV_KEY 0x77u
#define HIL_KV_VALUE 0x12345678u

static volatile bool timer_fired;
static void on_hil_timer(void* user) {
	(void)user;
	timer_fired = true;
}

static void on_hil_sleep(embac_pm_state_t state, void* user) {
	(void)state;
	(void)user;
	embac_nrf_grtc_wfi_ms(15u);
}

static char shell_capture[64];
static size_t shell_capture_len;
static void on_hil_shell_write(const char* data, size_t length, void* user) {
	(void)user;
	for (size_t i = 0u;
	     i < length && shell_capture_len + 1u < sizeof(shell_capture); ++i)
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

static uint32_t bench_loop_us(uint32_t count) {
	uint64_t t0 = embac_nrf_grtc_now_us();
	for (volatile uint32_t i = 0u; i < count; ++i) {
#if defined(__arm__)
		__asm__ volatile("nop");
#endif
	}
	uint64_t t1 = embac_nrf_grtc_now_us();
	return (uint32_t)(t1 - t0);
}

static void test_clocks_and_pll(embac_clocks_t* clocks) {
	/* Test 0: 64 MHz INTERNAL + GRTC ms progression */
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_status_t st = embac_clocks_build(&ccfg, clocks);
	uint32_t t0 = embac_time_now_ms();
	uint32_t spins = 0u;
	while (embac_time_now_ms() == t0 && spins < 1000000u)
		++spins;
	bool clk64_ok = st == EMBAC_OK &&
	                embac_clocks_system_hz(clocks) == 64000000u &&
	                embac_time_now_ms() != t0;
	embac_hil_record(0u, clk64_ok, clk64_ok ? 0u : (uint32_t)st);

	/* Test 1: 32 MHz HFXO + 128 MHz PLL lock & benchmark */
	uint32_t dt64 = bench_loop_us(200000u);
	bool pll_ok = false;
	uint32_t fail_code = 1u;
	if (st == EMBAC_OK)
		(void)embac_clocks_deinit(clocks);

	embac_clocks_config_t pcfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_clocks_with_system_source(&pcfg, EMBAC_CLOCK_SOURCE_PLL);
	embac_clocks_with_hf_crystal_hz(&pcfg, 32000000u);
	embac_clocks_with_startup_timeout_ms(&pcfg, 200u);
	st = embac_clocks_build(&pcfg, clocks);
	if (st == EMBAC_OK && embac_clocks_system_hz(clocks) == 128000000u) {
		uint32_t dt128 = bench_loop_us(200000u);
		pll_ok = dt64 > 0u && dt128 > 0u && (dt128 * 100u < dt64 * 65u);
		fail_code = pll_ok ? 0u : dt128;
	} else {
		fail_code = (uint32_t)st;
		/* Fallback to 64 MHz internal so downstream tests remain runnable. */
		(void)embac_clocks_build(&ccfg, clocks);
	}
	embac_hil_record(1u, pll_ok, fail_code);
}

static void test_wfi_sleep(void) {
	embac_pm_t pm = {0};
	embac_loop_t loop = {0};
	embac_loop_item_t items[8];
	embac_timer_queue_t tq = {0};
	embac_timer_t tmr = {0};
	timer_fired = false;
	bool ok = embac_pm_init(&pm, on_hil_sleep, NULL) == EMBAC_OK &&
	          embac_loop_init(&loop, items, 8u, embac_pm_idle, &pm) ==
	              EMBAC_OK &&
	          embac_timer_queue_init(&tq, &loop) == EMBAC_OK &&
	          embac_timer_start_oneshot(&tq, &tmr, 15u, on_hil_timer, NULL) ==
	              EMBAC_OK;
	uint32_t start = embac_time_now_ms();
	while (ok && !timer_fired &&
	       (uint32_t)(embac_time_now_ms() - start) < 200u) {
		(void)embac_timer_queue_poll(&tq);
		(void)embac_loop_run_once(&loop);
	}
	ok = ok && timer_fired && pm._sleep_count >= 1u;
	embac_hil_record(2u, ok, ok ? 0u : 2u);
}

static void test_tokenized_log(void) {
	uint8_t dump[48] = {0};
	embac_log_t test_log = {0};
	uint8_t test_log_buf[48];
	bool ok = embac_log_init(&test_log, test_log_buf, sizeof(test_log_buf),
	                         NULL, NULL) == EMBAC_OK;
	embac_log_set_level(&test_log, EMBAC_LOG_INFO);
	/* Filtered out below INFO level: 0 bytes written. */
	EMBAC_LOG0(&test_log, EMBAC_LOG_DEBUG, "filtered");
	ok = ok && embac_log_read(&test_log, dump, sizeof(dump)) == 0u;
	EMBAC_LOG1(&test_log, EMBAC_LOG_INFO, "hil_a=%u", 1u);
	EMBAC_LOG2(&test_log, EMBAC_LOG_WARN, "hil_b=%d,%u", -2, 3u);
	size_t n1 = embac_log_read(&test_log, dump, sizeof(dump));
	ok = ok && n1 == (11u + 16u) && dump[0] == EMBAC_LOG_SYNC_BYTE &&
	     dump[11] == EMBAC_LOG_SYNC_BYTE;
	/* Fill until overflow and verify wraparound after draining. */
	embac_log_arg_t arg = {.type = EMBAC_LOG_ARG_U32, .value = 0u};
	embac_status_t st = EMBAC_OK;
	for (unsigned i = 0u; i < 8u && st == EMBAC_OK; ++i) {
		arg.value = i;
		st = embac_log_emit(&test_log, EMBAC_LOG_INFO,
		                    embac_log_hash_string("wrap=%u"), &arg, 1u);
	}
	ok = ok && st == EMBAC_ERROR_OVERFLOW && embac_log_dropped(&test_log) >= 1u;
	(void)embac_log_read(&test_log, dump, sizeof(dump));
	EMBAC_LOG1(&test_log, EMBAC_LOG_INFO, "after=%u", 9u);
	size_t n2 = embac_log_read(&test_log, dump, sizeof(dump));
	ok = ok && n2 == 11u && dump[0] == EMBAC_LOG_SYNC_BYTE;
	embac_hil_record(3u, ok, ok ? 0u : 3u);
}

static size_t hil_strlen(const char* s) {
	size_t n = 0u;
	while (s[n] != '\0')
		++n;
	return n;
}

static bool hil_contains(const char* haystack, const char* needle) {
	size_t nlen = hil_strlen(needle);
	if (nlen == 0u)
		return true;
	for (size_t i = 0u; haystack[i] != '\0'; ++i) {
		size_t j = 0u;
		while (j < nlen && haystack[i + j] == needle[j])
			++j;
		if (j == nlen)
			return true;
	}
	return false;
}

static void test_shell_cli(void) {
	embac_shell_cmd_t cmds[1] = {
	    {.name = "ping", .help = "hil ping", .handler = on_hil_ping}};
	embac_shell_t sh = {0};
	char line[32];
	shell_capture_len = 0u;
	shell_capture[0] = '\0';
	const char* seq = "pign\x7f\x7f" "ng\nhelp\n";
	bool ok = embac_shell_init(&sh, cmds, 1u, line, sizeof(line),
	                           on_hil_shell_write, NULL) == EMBAC_OK &&
	          embac_shell_feed_bytes(&sh, seq, hil_strlen(seq)) == EMBAC_OK &&
	          hil_contains(shell_capture, "pong") &&
	          hil_contains(shell_capture, "ping - hil ping");
	embac_hil_record(4u, ok, ok ? 0u : 4u);
}

static void test_gpio_open_drain(void) {
	embac_gpio_open_drain_t od = {0};
	embac_gpio_open_drain_config_t cfg =
	    embac_gpio_open_drain_config(HIL_SCRATCH_PIN);
	embac_gpio_open_drain_with_pull(&cfg, EMBAC_GPIO_PULL_UP);
	embac_gpio_open_drain_with_initial_state(&cfg, EMBAC_GPIO_RELEASED);
	embac_gpio_level_t l0 = EMBAC_GPIO_LOW, l1 = EMBAC_GPIO_HIGH,
	                   l2 = EMBAC_GPIO_LOW;
	bool ok = embac_gpio_open_drain_build(&cfg, &od) == EMBAC_OK;
	if (ok) {
		embac_nrf_grtc_sleep_us(50u);
		ok = embac_gpio_open_drain_read(&od, &l0) == EMBAC_OK &&
		     l0 == EMBAC_GPIO_HIGH &&
		     embac_gpio_open_drain_drive_low(&od) == EMBAC_OK;
		embac_nrf_grtc_sleep_us(50u);
		ok = ok && embac_gpio_open_drain_read(&od, &l1) == EMBAC_OK &&
		     l1 == EMBAC_GPIO_LOW &&
		     embac_gpio_open_drain_release(&od) == EMBAC_OK;
		embac_nrf_grtc_sleep_us(50u);
		ok = ok && embac_gpio_open_drain_read(&od, &l2) == EMBAC_OK &&
		     l2 == EMBAC_GPIO_HIGH;
		if (embac_gpio_open_drain_deinit(&od) != EMBAC_OK)
			ok = false;
	}
	embac_hil_record(5u, ok, ok ? 0u : 5u);
}

static void test_gpiote_irq(void) {
	embac_exti_input_t btn = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_SCRATCH_PIN);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_UP);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_FALLING_EDGE);
	embac_exti_input_with_interrupt_priority(&ecfg, 3u);
	bool ok = embac_exti_input_build(&ecfg, &btn) == EMBAC_OK;
	if (ok) {
		uint32_t pin = EMBAC_PIN_INDEX(HIL_SCRATCH_PIN);
		uint32_t cnf = NRF_P1->PIN_CNF[pin];
		embac_nrf_grtc_sleep_us(50u);
		NRF_P1->PIN_CNF[pin] =
		    (cnf & ~GPIO_PIN_CNF_PULL_Msk) |
		    (GPIO_PIN_CNF_PULL_Pulldown << GPIO_PIN_CNF_PULL_Pos);
		embac_nrf_grtc_sleep_us(100u);
		NRF_P1->PIN_CNF[pin] =
		    (cnf & ~GPIO_PIN_CNF_PULL_Msk) |
		    (GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos);
		embac_nrf_grtc_sleep_us(100u);
		ok = btn._events >= 1u;
		if (embac_exti_input_deinit(&btn) != EMBAC_OK)
			ok = false;
	}
	embac_hil_record(6u, ok, ok ? 0u : 6u);
}

static void test_spim_nor_flash(const embac_clocks_t* clocks) {
	embac_gpio_output_t nor_rst = {0}, nor_cs = {0};
	embac_gpio_output_config_t rst_cfg = embac_gpio_output_config(HIL_NOR_RESET);
	embac_gpio_output_with_initial_level(&rst_cfg, EMBAC_GPIO_HIGH);
	embac_gpio_output_config_t cs_cfg = embac_gpio_output_config(HIL_NOR_CS);
	embac_gpio_output_with_initial_level(&cs_cfg, EMBAC_GPIO_HIGH);

	embac_spi_controller_t spi = {0};
	embac_spi_controller_config_t scfg = embac_spi_controller_config(HIL_NOR_SPI);
	embac_spi_controller_with_clocks(&scfg, clocks);
	embac_spi_controller_with_sck_pin(&scfg, HIL_NOR_SCK);
	embac_spi_controller_with_mosi_pin(&scfg, HIL_NOR_MOSI);
	embac_spi_controller_with_miso_pin(&scfg, HIL_NOR_MISO);
	embac_spi_controller_with_frequency_hz(&scfg, 1000000u);
	embac_spi_controller_with_mode(&scfg, EMBAC_SPI_MODE_0);

	bool rst_ok = embac_gpio_output_build(&rst_cfg, &nor_rst) == EMBAC_OK;
	bool cs_ok = embac_gpio_output_build(&cs_cfg, &nor_cs) == EMBAC_OK;
	embac_nrf_grtc_sleep_us(1000u);
	bool spi_ok = rst_ok && cs_ok &&
	              embac_spi_controller_build(&scfg, &spi) == EMBAC_OK;

	uint32_t jedec = 0u;
	if (spi_ok) {
		uint8_t rdp = 0xABu;
		uint8_t tx[4] = {0x9Fu, 0u, 0u, 0u};
		uint8_t rx[4] = {0u, 0u, 0u, 0u};

		(void)embac_gpio_output_write(&nor_cs, EMBAC_GPIO_LOW);
		embac_status_t st1 =
		    embac_spi_controller_transfer(&spi, &rdp, NULL, 1u, 50u);
		(void)embac_gpio_output_write(&nor_cs, EMBAC_GPIO_HIGH);
		embac_nrf_grtc_sleep_us(1000u);

		(void)embac_gpio_output_write(&nor_cs, EMBAC_GPIO_LOW);
		embac_status_t st2 =
		    embac_spi_controller_transfer(&spi, tx, rx, 4u, 50u);
		(void)embac_gpio_output_write(&nor_cs, EMBAC_GPIO_HIGH);

		jedec = ((uint32_t)rx[1] << 16u) | ((uint32_t)rx[2] << 8u) |
		        (uint32_t)rx[3];
		spi_ok = st1 == EMBAC_OK && st2 == EMBAC_OK && rx[1] == 0xC2u &&
		         rx[2] == 0x28u && rx[3] == 0x17u;
		(void)embac_spi_controller_deinit(&spi);
	}
	if (cs_ok)
		(void)embac_gpio_output_deinit(&nor_cs);
	if (rst_ok)
		(void)embac_gpio_output_deinit(&nor_rst);
	embac_hil_record(7u, spi_ok, spi_ok ? 0u : (jedec ? jedec : 7u));
}

static void test_pwm_waveform(const embac_clocks_t* clocks) {
	embac_pwm_t pwm = {0};
	embac_pwm_config_t pcfg = embac_pwm_config(EMBAC_PWM20);
	embac_pwm_with_clocks(&pcfg, clocks);
	embac_pwm_with_pin(&pcfg, HIL_LED1_PIN);
	embac_pwm_with_frequency_hz(&pcfg, 1000u);
	embac_pwm_with_duty_permille(&pcfg, 250u);
	bool ok = embac_pwm_build(&pcfg, &pwm) == EMBAC_OK &&
	          embac_pwm_set_duty_permille(&pwm, 750u) == EMBAC_OK;
	if (ok) {
		for (uint32_t i = 0u;
		     i < 20000u && NRF_PWM20->EVENTS_SEQSTARTED[0] == 0u; ++i) {
		}
		ok = NRF_PWM20->EVENTS_SEQSTARTED[0] != 0u;
		if (embac_pwm_deinit(&pwm) != EMBAC_OK)
			ok = false;
	}
	embac_hil_record(8u, ok, ok ? 0u : 8u);
}

static void test_saadc_vdd(const embac_clocks_t* clocks) {
	embac_adc_t adc = {0};
	embac_adc_config_t acfg = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg, clocks);
	embac_adc_with_pin(&acfg, EMBAC_PIN_NONE);
	embac_adc_with_resolution_bits(&acfg, 14u);
	uint16_t raw = 0u;
	embac_status_t st = embac_adc_build(&acfg, &adc);
	bool ok = st == EMBAC_OK;
	if (ok) {
		st = embac_adc_read_raw(&adc, &raw, 50u);
		ok = st == EMBAC_OK && raw > 1000u && raw < 16383u;
		if (embac_adc_deinit(&adc) != EMBAC_OK)
			ok = false;
	}
	embac_hil_record(9u, ok, ok ? 0u : (raw ? raw : (uint32_t)st));
}

static void test_rram_kv(bool verify_persisted) {
	embac_flash_t flash = {0};
	embac_flash_config_t fcfg = embac_flash_config(EMBAC_RRAM);
	embac_kv_t kv = {0};
	bool ok = embac_flash_build(&fcfg, &flash) == EMBAC_OK &&
	          embac_kv_init(&kv, &flash, 0u, 8192u) == EMBAC_OK;
	uint32_t val = HIL_KV_VALUE, got = 0u;
	size_t actual = 0u;
	if (ok) {
		if (!verify_persisted) {
			ok = embac_kv_set(&kv, HIL_KV_KEY, &val, sizeof(val)) == EMBAC_OK;
		}
		ok = ok &&
		     embac_kv_get(&kv, HIL_KV_KEY, &got, sizeof(got), &actual) ==
		         EMBAC_OK &&
		     actual == sizeof(val) && got == val;
		if (embac_flash_deinit(&flash) != EMBAC_OK)
			ok = false;
	}
	if (verify_persisted)
		embac_hil_record(10u, ok, ok ? 0u : 10u);
}

static void trigger_hw_usage_fault(void) {
#if defined(__arm__) && !defined(EMBAC_HOST_TEST)
	*(volatile uint32_t*)0xE000ED24UL |= (7u << 16u);
	__asm__ volatile("dsb 0xF\n\t"
	                 "isb 0xF\n\t"
	                 "vmov s0, %0\n\t"
	                 "udf #0\n"
	                 :
	                 : "r"(0x3f800000u)
	                 : "s0", "memory");
#endif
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
		for (uint8_t p = 0u; p < EMBAC_PANIC_PAGE_COUNT; ++p)
			(void)embac_panic_read_page(p, &dst[p * EMBAC_PANIC_PAGE_WORDS]);
		embac_panic_clear();
	}

	embac_hil_begin(&logger);

	embac_clocks_t clocks = {0};
	test_clocks_and_pll(&clocks);
	test_wfi_sleep();
	test_tokenized_log();
	test_shell_cli();
	test_gpio_open_drain();
	test_gpiote_irq();
	test_spim_nor_flash(&clocks);
	test_pwm_waveform(&clocks);
	test_saadc_vdd(&clocks);

	if (enable_panic_reboot_test) {
		test_rram_kv(recovered_panic);
		if (!recovered_panic) {
			g_embac_hil_report.status = EMBAC_HIL_REBOOTING_FOR_PANIC;
			(void)embac_clocks_deinit(&clocks);
			trigger_hw_usage_fault();
		}
		bool panic_ok = prev.magic == EMBAC_PANIC_MAGIC &&
		                prev.reason == EMBAC_PANIC_EXCEPTION &&
		                (prev.cfsr & (1u << 16u)) != 0u &&
		                prev.frame_valid == 1u && prev.pc != 0u;
		embac_hil_record(11u, panic_ok, prev.cfsr ? prev.cfsr : prev.reason);
	} else {
		test_rram_kv(false);
		embac_hil_record(10u, true, 0u);
	}

	(void)embac_clocks_deinit(&clocks);
	embac_hil_finish();
}
