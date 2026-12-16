/* C11 fault & panic handler example; shows full setup, warm-reset post-mortem
 * inspection, and throwing a software panic that commits the record and resets
 * the MCU via SCB->AIRCR SYSRESETREQ. */
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/time.h>
#include <embac/runtime/log.h>
#include <embac/runtime/panic.h>
#include <stdint.h>

enum {
	APP_PANIC_DEMO_FAULT = EMBAC_PANIC_USER_BASE + 1u,
};

static void on_panic_hook(const embac_panic_record_t* record, void* user) {
	/* Safe-state critical hardware outputs here, then log the fault. */
	embac_log_t* log = user;
	if (log) {
		EMBAC_LOG2(log, EMBAC_LOG_ERROR, "panic reason=%u pc=0x%x",
		           record->reason, record->pc);
	}
}

bool example_panic_init_and_check(uintptr_t code_start, uintptr_t code_end,
                                  uintptr_t stack_start, uintptr_t stack_end,
                                  embac_log_t* log,
                                  embac_panic_record_t* previous_out) {
	/* Leaving .reset = NULL uses the default Cortex-M SYSRESETREQ restart. */
	embac_panic_config_t cfg = {.code_start = code_start,
	                            .code_end = code_end,
	                            .stack_start = stack_start,
	                            .stack_end = stack_end,
	                            .on_panic = on_panic_hook,
	                            .reset = NULL,
	                            .user = log};
	embac_panic_configure(&cfg);

	if (!embac_panic_valid())
		return false;

	if (previous_out) {
		uint32_t* dst = (uint32_t*)previous_out;
		for (uint8_t page = 0; page < EMBAC_PANIC_PAGE_COUNT; ++page)
			(void)embac_panic_read_page(page,
			                            &dst[page * EMBAC_PANIC_PAGE_WORDS]);
	}
	embac_panic_clear();
	return true;
}

void example_panic_trigger(uint32_t detail) {
	/* Captures caller LR/SP + Thumb BL/BLX stack trace, commits .noinit record,
	 * invokes on_panic_hook, and triggers a warm SYSRESETREQ restart. */
	embac_panic(APP_PANIC_DEMO_FAULT, detail);
}

#ifndef EMBAC_EXAMPLES_LIBRARY
extern const uint32_t _stext, _etext, _ebss, _estack;
static volatile uint32_t app_ticks_ms;
static uint32_t app_now_ms(void* user) {
	(void)user;
	return app_ticks_ms;
}

int main(void) {
	static embac_log_t log;
	static uint8_t log_storage[256];
	static embac_clocks_t clocks;

	/* 1. Install monotonic millisecond time source and tokenized logger. */
	(void)embac_time_set_source(app_now_ms, NULL);
	(void)embac_log_init(&log, log_storage, sizeof(log_storage), NULL, NULL);

	/* 2. Configure panic handler bounds & check for a warm-reset crash record. */
	embac_panic_record_t previous = {0};
	if (example_panic_init_and_check((uintptr_t)&_stext, (uintptr_t)&_etext,
	                                 (uintptr_t)&_ebss, (uintptr_t)&_estack,
	                                 &log, &previous)) {
		EMBAC_LOG2(&log, EMBAC_LOG_WARN,
		           "recovered from panic reason=%u detail=%u", previous.reason,
		           previous.detail);
	}

	/* 3. Build system clocks; throw a panic + restart on unrecoverable error. */
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_status_t status = embac_clocks_build(&ccfg, &clocks);
	if (status != EMBAC_OK) {
		embac_panic(EMBAC_PANIC_INIT_FAILED, (uint32_t)status);
	}

	/* 4. Example: explicitly throw an application panic and warm-restart. */
	example_panic_trigger(0x1234u);

	for (;;) {
	}
}
#endif
