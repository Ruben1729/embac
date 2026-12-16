/* Standalone on-target HIL firmware for PCA10184 (nRF54LM20 DK):
 * runs 16 zero-wire silicon tests (+ 7 wired loopback tests when enabled),
 * keeps 2.4 GHz BLE advertising ("embac-nrf54") live, and hosts embac_shell
 * (ping, status, logdump) over VCOM UART (COM7). */
#include <embac/bluetooth.h>
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/gpio.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <embac/services/shell.h>
#include <embac_nrf54_grtc.h>
#include <nrf.h>
#include <string.h>

#include "boards/nrf54lm20_dk.h"
#include "common/hil_runner.h"
#include "nrf_bt_transport.h"

extern const uint32_t _stext, _etext, _ebss, _estack;

extern void embac_hil_run_internal_suite(uintptr_t code_start,
                                         uintptr_t code_end,
                                         uintptr_t stack_start,
                                         uintptr_t stack_end,
                                         bool enable_panic_reboot_test);
#ifdef EMBAC_HIL_LOOPBACK
extern void embac_hil_run_loopback_suite(void);
#endif

static embac_clocks_t app_clocks;
static embac_bt_t app_ble;
static uint8_t ble_batt_init = 100u;
static embac_bt_gatt_characteristic_t ble_batt_chars[1] = {
    {.uuid = EMBAC_BT_UUID16(0x2A19u),
     .properties = EMBAC_BT_GATT_READ | EMBAC_BT_GATT_NOTIFY,
     .maximum_length = 1u,
     .initial_value = &ble_batt_init,
     .initial_length = 1u}};
static embac_bt_gatt_service_t ble_batt_service = {
    .uuid = EMBAC_BT_UUID16(0x180Fu),
    .characteristics = ble_batt_chars,
    .count = 1u};

static embac_uart_t vcom_uart;
static volatile bool vcom_tx_done = true;
static volatile bool vcom_rx_ready;
static volatile embac_status_t vcom_rx_status = EMBAC_OK;
static volatile size_t vcom_rx_len;
static uint8_t vcom_rx_byte;
static uint8_t vcom_tx_buf[128];

static void on_vcom_tx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	(void)status;
	(void)transferred;
	vcom_tx_done = true;
}

static void on_vcom_rx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	vcom_rx_status = status;
	vcom_rx_len = transferred;
	vcom_rx_ready = true;
}

static void vcom_write(const char* data, size_t length, void* user) {
	(void)user;
	size_t offset = 0u;
	while (offset < length) {
		size_t chunk = length - offset;
		if (chunk > sizeof(vcom_tx_buf))
			chunk = sizeof(vcom_tx_buf);
		uint32_t start = embac_time_now_ms();
		while (!vcom_tx_done &&
		       (uint32_t)(embac_time_now_ms() - start) < 100u) {
		}
		if (!vcom_tx_done)
			return;
		memcpy(vcom_tx_buf, data + offset, chunk);
		vcom_tx_done = false;
		if (embac_uart_write_async(&vcom_uart, vcom_tx_buf, chunk, on_vcom_tx,
		                           NULL) != EMBAC_OK) {
			vcom_tx_done = true;
			return;
		}
		start = embac_time_now_ms();
		while (!vcom_tx_done &&
		       (uint32_t)(embac_time_now_ms() - start) < 100u) {
		}
		offset += chunk;
	}
}

typedef struct {
	char* buf;
	size_t len;
	size_t cap;
} fmt_buf_t;

static size_t hil_strlen(const char* s) {
	size_t n = 0u;
	while (s[n] != '\0')
		++n;
	return n;
}

static void fmt_str(fmt_buf_t* f, const char* s) {
	while (*s && f->len + 1u < f->cap)
		f->buf[f->len++] = *s++;
	f->buf[f->len] = '\0';
}

static void fmt_u32(fmt_buf_t* f, uint32_t v) {
	char tmp[12];
	size_t n = 0u;
	do {
		tmp[n++] = (char)('0' + (v % 10u));
		v /= 10u;
	} while (v != 0u && n < sizeof(tmp));
	while (n > 0u && f->len + 1u < f->cap)
		f->buf[f->len++] = tmp[--n];
	f->buf[f->len] = '\0';
}

static void fmt_hex32(fmt_buf_t* f, uint32_t v) {
	static const char hex[] = "0123456789ABCDEF";
	fmt_str(f, "0x");
	for (int shift = 28; shift >= 0 && f->len + 1u < f->cap; shift -= 4)
		f->buf[f->len++] = hex[(v >> (unsigned)shift) & 0xfu];
	f->buf[f->len] = '\0';
}

static void format_summary(char* out, size_t cap, bool include_masks) {
	fmt_buf_t f = {.buf = out, .len = 0u, .cap = cap};
	bool pass = g_embac_hil_report.status == EMBAC_HIL_PASSED;
	fmt_str(&f, "EMBAC_HIL_DONE status=");
	fmt_str(&f, pass ? "PASS" : "FAIL");
	fmt_str(&f, " passed=");
	fmt_u32(&f, g_embac_hil_report.passed);
	fmt_str(&f, "/");
	fmt_u32(&f, g_embac_hil_report.total);
	if (!pass) {
		fmt_str(&f, " first_fail=");
		fmt_u32(&f, g_embac_hil_report.first_fail_test);
		fmt_str(&f, ":");
		fmt_u32(&f, g_embac_hil_report.first_fail_code);
	}
	if (include_masks) {
		fmt_str(&f, " pass_mask=");
		fmt_hex32(&f, g_embac_hil_report.pass_mask);
		fmt_str(&f, " fail_mask=");
		fmt_hex32(&f, g_embac_hil_report.fail_mask);
	}
	fmt_str(&f, "\r\n");
}

static int cmd_ping(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)argc;
	(void)argv;
	(void)user;
	embac_shell_puts(sh, "pong\r\n");
	return 0;
}

static int cmd_status(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)argc;
	(void)argv;
	(void)user;
	char msg[128];
	format_summary(msg, sizeof(msg), true);
	embac_shell_puts(sh, msg);
	return 0;
}

static int cmd_logdump(embac_shell_t* sh, int argc, char** argv, void* user) {
	(void)argc;
	(void)argv;
	(void)user;
	static const char hex[] = "0123456789ABCDEF";
	size_t n = 0u;
	const uint8_t* raw = embac_hil_log_bytes(&n);
	embac_shell_puts(sh, "EMBAC_LOG_HEX ");
	char chunk[65];
	size_t pos = 0u;
	for (size_t i = 0u; i < n; ++i) {
		chunk[pos++] = hex[(raw[i] >> 4u) & 0x0Fu];
		chunk[pos++] = hex[raw[i] & 0x0Fu];
		if (pos == 64u) {
			chunk[pos] = '\0';
			embac_shell_puts(sh, chunk);
			pos = 0u;
		}
	}
	if (pos > 0u) {
		chunk[pos] = '\0';
		embac_shell_puts(sh, chunk);
	}
	embac_shell_puts(sh, "\r\n");
	return 0;
}

static void derive_static_random_addr(uint8_t out[6]) {
	uint32_t a0 = NRF_FICR_NS->DEVICEADDR[0];
	uint32_t a1 = NRF_FICR_NS->DEVICEADDR[1];
	out[0] = (uint8_t)(a0 & 0xFFu);
	out[1] = (uint8_t)((a0 >> 8u) & 0xFFu);
	out[2] = (uint8_t)((a0 >> 16u) & 0xFFu);
	out[3] = (uint8_t)((a0 >> 24u) & 0xFFu);
	out[4] = (uint8_t)(a1 & 0xFFu);
	out[5] = (uint8_t)(((a1 >> 8u) & 0x3Fu) | 0xC0u);
	/* Guarantee BLE spec random static address validity (neither all-0 nor all-1) */
	if (out[0] == 0x00u && out[1] == 0x00u && out[2] == 0x00u &&
	    out[3] == 0x00u && out[4] == 0x00u && (out[5] & 0x3Fu) == 0x00u)
		out[0] = 0x54u;
	if (out[0] == 0xFFu && out[1] == 0xFFu && out[2] == 0xFFu &&
	    out[3] == 0xFFu && out[4] == 0xFFu && (out[5] & 0x3Fu) == 0x3Fu)
		out[0] = 0x54u;
}

static void test_ble_cracen_and_radio(const embac_clocks_t* clocks) {
	/* Test 15: CRACEN hardware TRNG + 2.4 GHz NRF_RADIO BLE 1M advertising */
	uint32_t fail = 150u;
	uint8_t addr[6];
	derive_static_random_addr(addr);

	embac_bt_config_t bcfg = embac_bt_config();
	embac_bt_with_clocks(&bcfg, clocks);
	embac_bt_with_name(&bcfg, "embac-nrf54");
	embac_bt_with_identity(&bcfg, addr);

	bool ok = embac_bt_build(&bcfg, &app_ble) == EMBAC_OK &&
	          embac_bt_gatt_service_register(&app_ble, &ble_batt_service) ==
	              EMBAC_OK &&
	          embac_bt_enable(&app_ble, 200u) == EMBAC_OK &&
	          app_ble.state == EMBAC_BT_READY;
	if (!ok)
		fail = 151u;

	if (ok) {
		uint8_t rnd_a[16] = {0}, rnd_b[16] = {0};
		ok = embac_bt_random(&app_ble, rnd_a, sizeof(rnd_a)) == EMBAC_OK &&
		     embac_bt_random(&app_ble, rnd_b, sizeof(rnd_b)) == EMBAC_OK;
		bool differs = false;
		uint32_t seen_low_nibble_mask = 0u;
		for (size_t i = 0u; i < sizeof(rnd_a); ++i) {
			if (rnd_a[i] != rnd_b[i])
				differs = true;
			seen_low_nibble_mask |= (1u << (rnd_a[i] & 0x0Fu));
			seen_low_nibble_mask |= (1u << (rnd_b[i] & 0x0Fu));
		}
		uint32_t distinct_nibbles = 0u;
		for (unsigned b = 0u; b < 16u; ++b)
			if ((seen_low_nibble_mask & (1u << b)) != 0u)
				++distinct_nibbles;
		ok = ok && differs && distinct_nibbles >= 6u;
		if (!ok)
			fail = 152u;
	}

	if (ok) {
		uint8_t updated_lvl = 99u;
		ok = embac_bt_gatt_update(&app_ble, &ble_batt_chars[0], &updated_lvl,
		                          1u) == EMBAC_OK &&
		     embac_bt_le_adv_start(&app_ble, 0x0020u, 0x0040u) == EMBAC_OK &&
		     app_ble.state == EMBAC_BT_ADVERTISING;
		if (ok) {
			embac_nrf_grtc_sleep_us(25000u);
			ok = embac_bt_poll(&app_ble) == EMBAC_OK &&
			     embac_nrf_bt_transport_tx_count() >= 6u &&
			     embac_bt_le_adv_stop(&app_ble) == EMBAC_OK &&
			     app_ble.state == EMBAC_BT_READY &&
			     embac_bt_le_adv_start(&app_ble, 0x00A0u, 0x00A0u) ==
			         EMBAC_OK &&
			     app_ble.state == EMBAC_BT_ADVERTISING;
		}
		if (!ok)
			fail = 153u;
	}

	embac_hil_record(15u, ok, ok ? 0u : fail);
}

int main(void) {
	embac_nrf_grtc_init();
	(void)embac_time_set_source(embac_nrf_grtc_now_ms, NULL);

	embac_hil_run_internal_suite((uintptr_t)&_stext, (uintptr_t)&_etext,
	                             (uintptr_t)&_ebss, (uintptr_t)&_estack, true);
#ifdef EMBAC_HIL_LOOPBACK
	embac_hil_run_loopback_suite();
#endif

	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_clocks_with_system_source(&ccfg, EMBAC_CLOCK_SOURCE_PLL);
	embac_clocks_with_hf_crystal_hz(&ccfg, 32000000u);
	embac_clocks_with_startup_timeout_ms(&ccfg, 200u);
	if (embac_clocks_build(&ccfg, &app_clocks) != EMBAC_OK) {
		embac_clocks_config_t def = embac_clocks_config(EMBAC_CLOCKS);
		(void)embac_clocks_build(&def, &app_clocks);
	}

	test_ble_cracen_and_radio(&app_clocks);
	embac_hil_finish();

	embac_gpio_output_t led = {0};
	embac_gpio_output_config_t lcfg = embac_gpio_output_config(HIL_LED0_PIN);
	(void)embac_gpio_output_build(&lcfg, &led);

	embac_uart_config_t ucfg = embac_uart_config(HIL_VCOM_UART);
	embac_uart_with_clocks(&ucfg, &app_clocks);
	embac_uart_with_tx_pin(&ucfg, HIL_VCOM_TX);
	embac_uart_with_rx_pin(&ucfg, HIL_VCOM_RX);
	embac_uart_with_baudrate(&ucfg, 115200u);
	embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_INTERRUPT);
	embac_uart_with_interrupt_priority(&ucfg, 3u);
	bool vcom_ok = embac_uart_build(&ucfg, &vcom_uart) == EMBAC_OK;

	embac_shell_cmd_t cmds[3] = {
	    {.name = "ping", .help = "reply pong", .handler = cmd_ping},
	    {.name = "status", .help = "print HIL status", .handler = cmd_status},
	    {.name = "logdump",
	     .help = "dump tokenized embac_log frames",
	     .handler = cmd_logdump}};
	embac_shell_t shell = {0};
	char line_buf[64];
	(void)embac_shell_init(&shell, cmds, 3u, line_buf, sizeof(line_buf),
	                       vcom_write, NULL);

	if (vcom_ok) {
		char summary[96];
		format_summary(summary, sizeof(summary), false);
		vcom_write(summary, hil_strlen(summary), NULL);
		(void)embac_uart_read_async(&vcom_uart, &vcom_rx_byte, 1u, on_vcom_rx,
		                            NULL);
	}

	uint32_t period =
	    g_embac_hil_report.status == EMBAC_HIL_PASSED ? 1000u : 150u;
	bool high = false;
	uint32_t last = embac_time_now_ms();
	for (;;) {
		if (app_ble.state == EMBAC_BT_ADVERTISING)
			(void)embac_bt_poll(&app_ble);
		if (vcom_ok && vcom_rx_ready) {
			uint8_t ch = vcom_rx_byte;
			embac_status_t st = vcom_rx_status;
			size_t n = vcom_rx_len;
			vcom_rx_ready = false;
			(void)embac_uart_read_async(&vcom_uart, &vcom_rx_byte, 1u,
			                            on_vcom_rx, NULL);
			if (st == EMBAC_OK && n == 1u)
				(void)embac_shell_feed_bytes(&shell, (const char*)&ch, 1u);
		}
		if ((uint32_t)(embac_time_now_ms() - last) >= period) {
			last = embac_time_now_ms();
			high = !high;
			(void)embac_gpio_output_write(&led, high ? EMBAC_GPIO_HIGH
			                                         : EMBAC_GPIO_LOW);
		}
		__asm__ volatile("nop");
	}
}
