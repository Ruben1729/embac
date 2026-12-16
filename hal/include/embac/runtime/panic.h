/* Generic Cortex-M / host-testable fault & panic recorder for embac.
 * Captures software panics and Cortex-M hardware exceptions (HardFault,
 * MemManage, BusFault, UsageFault, SecureFault) into a warm-reset .noinit
 * record with validated Thumb BL/BLX stack trace and pluggable policy hooks. */
#ifndef EMBAC_RUNTIME_PANIC_H
#define EMBAC_RUNTIME_PANIC_H

#include <embac/hal/types.h>

#define EMBAC_PANIC_MAGIC 0x454D504Eu /* 'EMPN' */
#define EMBAC_PANIC_VERSION 1u
#define EMBAC_PANIC_TRACE_DEPTH 8u
#define EMBAC_PANIC_PAGE_COUNT 7u
#define EMBAC_PANIC_PAGE_WORDS 4u

typedef enum {
	EMBAC_PANIC_EXCEPTION = 1,
	EMBAC_PANIC_ASSERT = 2,
	EMBAC_PANIC_INIT_FAILED = 3,
	EMBAC_PANIC_STACK_OVERFLOW = 4,
	EMBAC_PANIC_USER_BASE = 0x100
} embac_panic_reason_t;

typedef struct {
	uint32_t magic, version, reason, detail;
	uint32_t exception, exc_return, frame_sp, frame_valid;
	uint32_t pc, lr, xpsr;
	uint32_t cfsr, hfsr, mmfar, bfar;
	uint32_t sfsr, sfar, _reserved[2];
	uint32_t trace_count, trace[EMBAC_PANIC_TRACE_DEPTH];
} embac_panic_record_t;

_Static_assert(sizeof(embac_panic_record_t) ==
                   EMBAC_PANIC_PAGE_COUNT * EMBAC_PANIC_PAGE_WORDS *
                       sizeof(uint32_t),
               "panic record must match page geometry");

typedef void (*embac_panic_hook_fn)(const embac_panic_record_t* record,
                                    void* user);
typedef void (*embac_panic_reset_fn)(void* user);

typedef struct {
	uintptr_t code_start, code_end;
	uintptr_t stack_start, stack_end;
	embac_panic_hook_fn on_panic;
	embac_panic_reset_fn reset;
	void* user;
} embac_panic_config_t;

extern volatile embac_panic_record_t embac_panic_state;

/* Configure memory bounds for stack unwinding and optional app policy hooks. */
void embac_panic_configure(const embac_panic_config_t* config);

/* Warm-reset inspection helpers (call on boot before clearing). */
bool embac_panic_valid(void);
const volatile embac_panic_record_t* embac_panic_record(void);
bool embac_panic_read_page(uint8_t page,
                           uint32_t words[EMBAC_PANIC_PAGE_WORDS]);
void embac_panic_clear(void);

/* Trigger a software panic (captures caller LR/SP, commits record, resets). */
void embac_panic(uint32_t reason, uint32_t detail);

/* Low-level entry points invoked by Cortex-M exception/software trampolines
 * (also callable directly in host tests). */
void embac_panic_software(uint32_t reason, uint32_t detail, uintptr_t sp,
                          uint32_t lr);
void embac_panic_exception(uintptr_t frame_sp, uint32_t exc_return);

#if !defined(EMBAC_HOST_TEST) && defined(__arm__)
/* Cortex-M fault vector entry (HardFault/MemManage/BusFault/UsageFault).
 * Switches to a dedicated panic stack and calls embac_panic_exception(). */
void embac_panic_fault_handler(void);
#endif

#ifdef EMBAC_HOST_TEST
typedef struct {
	uint32_t ipsr, cfsr, hfsr, mmfar, bfar, sfsr, sfar;
} embac_panic_test_scb_t;
extern embac_panic_test_scb_t embac_panic_test_scb;
#endif

#endif
