/* Standalone on-target HIL firmware for nRF54LM20A (zero-wire suite). */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/gpio.h>
#include <embac/hal/time.h>

#include "boards/nrf54lm20_dk.h"
#include "common/hil_runner.h"

extern volatile uint32_t embac_systick_ms;
extern const uint32_t _stext, _etext, _ebss, _estack;

extern void embac_hil_run_internal_suite(uintptr_t code_start,
                                         uintptr_t code_end,
                                         uintptr_t stack_start,
                                         uintptr_t stack_end,
                                         bool enable_panic_reboot_test);

static uint32_t systick_now_ms(void* user) {
	(void)user;
	return embac_systick_ms;
}

int main(void) {
	(void)embac_time_set_source(systick_now_ms, NULL);

	embac_hil_run_internal_suite((uintptr_t)&_stext, (uintptr_t)&_etext,
	                             (uintptr_t)&_ebss, (uintptr_t)&_estack, true);

	/* Visual heartbeat: slow blink = PASS, fast blink = FAIL. */
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	(void)embac_clocks_build(&ccfg, &clocks);

	embac_gpio_output_t led = {0};
	embac_gpio_output_config_t lcfg = embac_gpio_output_config(HIL_LED_PIN);
	(void)embac_gpio_output_build(&lcfg, &led);

	uint32_t period =
	    g_embac_hil_report.status == EMBAC_HIL_PASSED ? 1000u : 150u;
	bool high = false;
	uint32_t last = embac_time_now_ms();
	for (;;) {
		if ((uint32_t)(embac_time_now_ms() - last) >= period) {
			last = embac_time_now_ms();
			high = !high;
			(void)embac_gpio_output_write(&led, high ? EMBAC_GPIO_HIGH
			                                         : EMBAC_GPIO_LOW);
		}
		__asm__ volatile("nop");
	}
}
