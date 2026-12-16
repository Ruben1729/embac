/* Standalone on-target HIL firmware for PCA10184 (nRF54LM20 DK):
 * runs 12 zero-wire silicon tests, emits VCOM summary, and hosts embac_shell. */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/gpio.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <embac/services/shell.h>
#include <embac_nrf54_grtc.h>
#include <string.h>

#include "boards/nrf54lm20_dk.h"
#include "common/hil_runner.h"

extern const uint32_t _stext, _etext, _ebss, _estack;

extern void embac_hil_run_internal_suite(uintptr_t code_start,
                                         uintptr_t code_end,
                                         uintptr_t stack_start,
                                         uintptr_t stack_end,
                                         bool enable_panic_reboot_test);
#ifdef EMBAC_HIL_LOOPBACK
extern void embac_hil_run_loopback_suite(void);
#endif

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

int main(void) {
	embac_nrf_grtc_init();
	(void)embac_time_set_source(embac_nrf_grtc_now_ms, NULL);

	embac_hil_run_internal_suite((uintptr_t)&_stext, (uintptr_t)&_etext,
	                             (uintptr_t)&_ebss, (uintptr_t)&_estack, true);
#ifdef EMBAC_HIL_LOOPBACK
	embac_hil_run_loopback_suite();
#endif

	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	(void)embac_clocks_build(&ccfg, &clocks);

	embac_gpio_output_t led = {0};
	embac_gpio_output_config_t lcfg = embac_gpio_output_config(HIL_LED0_PIN);
	(void)embac_gpio_output_build(&lcfg, &led);

	embac_uart_config_t ucfg = embac_uart_config(HIL_VCOM_UART);
	embac_uart_with_clocks(&ucfg, &clocks);
	embac_uart_with_tx_pin(&ucfg, HIL_VCOM_TX);
	embac_uart_with_rx_pin(&ucfg, HIL_VCOM_RX);
	embac_uart_with_baudrate(&ucfg, 115200u);
	embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_INTERRUPT);
	embac_uart_with_interrupt_priority(&ucfg, 3u);
	bool vcom_ok = embac_uart_build(&ucfg, &vcom_uart) == EMBAC_OK;

	embac_shell_cmd_t cmds[2] = {
	    {.name = "ping", .help = "reply pong", .handler = cmd_ping},
	    {.name = "status", .help = "print HIL status", .handler = cmd_status}};
	embac_shell_t shell = {0};
	char line_buf[64];
	(void)embac_shell_init(&shell, cmds, 2u, line_buf, sizeof(line_buf),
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
