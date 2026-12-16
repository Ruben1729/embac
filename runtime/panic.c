/* Keep lazy FP stacking untouched during Cortex-M exception capture. */
#if defined(__GNUC__) && !defined(__clang__) && defined(__arm__) && \
    !defined(__ARM_ARCH_6M__) && !defined(__ARM_ARCH_8M_BASE__)
#pragma GCC target("general-regs-only")
#endif

#include <embac/runtime/panic.h>
#include <string.h>

/* Supported Cortex-M families:
 *   - Armv6-M:          Cortex-M0, Cortex-M0+, Cortex-M1
 *   - Armv7-M / 7E-M:   Cortex-M3, Cortex-M4, Cortex-M7
 *   - Armv8-M Baseline: Cortex-M23
 *   - Armv8-M / 8.1-M Mainline: Cortex-M33, Cortex-M35P, Cortex-M55, Cortex-M85
 */
#if defined(__ARM_ARCH_6M__) || defined(__ARM_ARCH_8M_BASE__)
#define EMBAC_PANIC_HAS_CFSR 0
#else
#define EMBAC_PANIC_HAS_CFSR 1
#endif

#if defined(__ARM_ARCH_8M_MAIN__) || defined(__ARM_ARCH_8_1M_MAIN__)
#define EMBAC_PANIC_HAS_SFSR 1
#else
#define EMBAC_PANIC_HAS_SFSR 0
#endif

/* Architectural Cortex-M SCB fault registers. */
#define SCB_AIRCR_ADDR 0xE000ED0CUL
#define SCB_CFSR_ADDR 0xE000ED28UL
#define SCB_HFSR_ADDR 0xE000ED2CUL
#define SCB_MMFAR_ADDR 0xE000ED34UL
#define SCB_BFAR_ADDR 0xE000ED38UL
#define SCB_SFSR_ADDR 0xE000EDE4UL
#define SCB_SFAR_ADDR 0xE000EDE8UL

#define SCB_AIRCR_VECTKEY (0x05FAUL << 16u)
#define SCB_AIRCR_SYSRESETREQ (1u << 2u)

#define CFSR_MSTKERR (1u << 4u)
#define CFSR_MUNSTKERR (1u << 3u)
#define CFSR_MLSPERR (1u << 5u)
#define CFSR_MMARVALID (1u << 7u)
#define CFSR_STKERR (1u << 12u)
#define CFSR_UNSTKERR (1u << 11u)
#define CFSR_LSPERR (1u << 13u)
#define CFSR_BFARVALID (1u << 15u)
#define SFSR_SFARVALID (1u << 6u)

#if defined(__ELF__)
__attribute__((section(".noinit")))
#endif
volatile embac_panic_record_t embac_panic_state;

static embac_panic_config_t panic_cfg;

#ifdef EMBAC_HOST_TEST
embac_panic_test_scb_t embac_panic_test_scb;
#endif

static void memory_barrier(void) {
#if !defined(EMBAC_HOST_TEST) && defined(__arm__)
	__asm__ volatile("dmb 0xF" ::: "memory");
#endif
}

static uint32_t read_ipsr(void) {
#ifdef EMBAC_HOST_TEST
	return embac_panic_test_scb.ipsr;
#elif defined(__arm__)
	uint32_t val;
	__asm__ volatile("mrs %0, ipsr" : "=r"(val));
	return val;
#else
	return 0u;
#endif
}

#if EMBAC_PANIC_HAS_CFSR || defined(EMBAC_HOST_TEST)
static uint32_t read_scb(uintptr_t addr) {
#ifdef EMBAC_HOST_TEST
	if (addr == SCB_CFSR_ADDR)
		return embac_panic_test_scb.cfsr;
	if (addr == SCB_HFSR_ADDR)
		return embac_panic_test_scb.hfsr;
	if (addr == SCB_MMFAR_ADDR)
		return embac_panic_test_scb.mmfar;
	if (addr == SCB_BFAR_ADDR)
		return embac_panic_test_scb.bfar;
	if (addr == SCB_SFSR_ADDR)
		return embac_panic_test_scb.sfsr;
	if (addr == SCB_SFAR_ADDR)
		return embac_panic_test_scb.sfar;
	return 0u;
#else
	return *(const volatile uint32_t*)addr;
#endif
}
#endif

void embac_panic_configure(const embac_panic_config_t* config) {
	if (config)
		panic_cfg = *config;
	else
		memset(&panic_cfg, 0, sizeof(panic_cfg));
}

bool embac_panic_valid(void) {
	return embac_panic_state.magic == EMBAC_PANIC_MAGIC &&
	       embac_panic_state.version == EMBAC_PANIC_VERSION;
}

const volatile embac_panic_record_t* embac_panic_record(void) {
	return &embac_panic_state;
}

void embac_panic_clear(void) {
	embac_panic_state.magic = 0u;
	memory_barrier();
}

bool embac_panic_read_page(uint8_t page,
                           uint32_t words[EMBAC_PANIC_PAGE_WORDS]) {
	if (!words || page >= EMBAC_PANIC_PAGE_COUNT || !embac_panic_valid())
		return false;
	const volatile uint32_t* raw =
	    (const volatile uint32_t*)&embac_panic_state;
	size_t base = (size_t)page * EMBAC_PANIC_PAGE_WORDS;
	for (unsigned i = 0; i < EMBAC_PANIC_PAGE_WORDS; ++i)
		words[i] = raw[base + i];
	return true;
}

static void record_begin(uint32_t reason, uint32_t detail) {
	embac_panic_state.magic = 0u;
	memory_barrier();
	embac_panic_state.version = EMBAC_PANIC_VERSION;
	embac_panic_state.reason = reason;
	embac_panic_state.detail = detail;
	embac_panic_state.exception = read_ipsr();
	embac_panic_state.exc_return = 0u;
	embac_panic_state.frame_sp = 0u;
	embac_panic_state.frame_valid = 0u;
	embac_panic_state.pc = 0u;
	embac_panic_state.lr = 0u;
	embac_panic_state.xpsr = 0u;
#if EMBAC_PANIC_HAS_CFSR || defined(EMBAC_HOST_TEST)
	uint32_t cfsr = read_scb(SCB_CFSR_ADDR);
	embac_panic_state.cfsr = cfsr;
	embac_panic_state.hfsr = read_scb(SCB_HFSR_ADDR);
	embac_panic_state.mmfar =
	    (cfsr & CFSR_MMARVALID) ? read_scb(SCB_MMFAR_ADDR) : 0u;
	embac_panic_state.bfar =
	    (cfsr & CFSR_BFARVALID) ? read_scb(SCB_BFAR_ADDR) : 0u;
#else
	embac_panic_state.cfsr = 0u;
	embac_panic_state.hfsr = 0u;
	embac_panic_state.mmfar = 0u;
	embac_panic_state.bfar = 0u;
#endif
#if (EMBAC_PANIC_HAS_SFSR && defined(__ARM_FEATURE_CMSE) && \
     __ARM_FEATURE_CMSE == 3) ||                            \
    defined(EMBAC_HOST_TEST)
	uint32_t sfsr = read_scb(SCB_SFSR_ADDR);
	embac_panic_state.sfsr = sfsr;
	embac_panic_state.sfar =
	    (sfsr & SFSR_SFARVALID) ? read_scb(SCB_SFAR_ADDR) : 0u;
#else
	embac_panic_state.sfsr = 0u;
	embac_panic_state.sfar = 0u;
#endif
	embac_panic_state._reserved[0] = 0u;
	embac_panic_state._reserved[1] = 0u;
	embac_panic_state.trace_count = 0u;
	for (unsigned i = 0; i < EMBAC_PANIC_TRACE_DEPTH; ++i)
		embac_panic_state.trace[i] = 0u;
}

static void trace_address(uint32_t address) {
	uint32_t count = embac_panic_state.trace_count;
	address &= ~1u;
	if (count < EMBAC_PANIC_TRACE_DEPTH &&
	    (count == 0u || address != embac_panic_state.trace[count - 1u])) {
		embac_panic_state.trace[count] = address;
		embac_panic_state.trace_count = count + 1u;
	}
}

/* Require a Thumb return address immediately after a BL or BLX instruction
 * inside the configured executable code range. */
static bool call_return_address(uintptr_t candidate) {
	if (panic_cfg.code_end <= panic_cfg.code_start + 4u)
		return false;
	uintptr_t address = candidate & ~(uintptr_t)1u;
	if (!(candidate & 1u) || address < panic_cfg.code_start + 4u ||
	    address >= panic_cfg.code_end)
		return false;
	const uint16_t* inst = (const uint16_t*)address;
	return ((inst[-2] & 0xf800u) == 0xf000u &&
	        (inst[-1] & 0xd000u) == 0xd000u) ||
	       (inst[-1] & 0xff87u) == 0x4780u;
}

static bool stack_range_valid(uintptr_t sp, size_t size) {
	if (panic_cfg.stack_end <= panic_cfg.stack_start ||
	    size > panic_cfg.stack_end - panic_cfg.stack_start)
		return false;
	return !(sp & (sizeof(uint32_t) - 1u)) && sp >= panic_cfg.stack_start &&
	       sp <= panic_cfg.stack_end - size;
}

static void trace_stack(uintptr_t sp) {
	if (!stack_range_valid(sp, sizeof(uint32_t)))
		return;
	for (unsigned i = 0;
	     i < 1024u && sp + sizeof(uint32_t) <= panic_cfg.stack_end &&
	     embac_panic_state.trace_count < EMBAC_PANIC_TRACE_DEPTH;
	     ++i, sp += sizeof(uint32_t)) {
		uintptr_t candidate = *(const uintptr_t*)sp;
		if (call_return_address(candidate))
			trace_address((uint32_t)candidate);
	}
}

static void commit_and_finish(void) {
	memory_barrier();
	embac_panic_state.magic = EMBAC_PANIC_MAGIC;
	memory_barrier();
	if (panic_cfg.on_panic) {
		embac_panic_record_t snapshot;
		memcpy(&snapshot, (const void*)&embac_panic_state, sizeof(snapshot));
		panic_cfg.on_panic(&snapshot, panic_cfg.user);
	}
	if (panic_cfg.reset) {
		panic_cfg.reset(panic_cfg.user);
		return;
	}
#if !defined(EMBAC_HOST_TEST) && defined(__arm__)
	*(volatile uint32_t*)SCB_AIRCR_ADDR =
	    SCB_AIRCR_VECTKEY | SCB_AIRCR_SYSRESETREQ;
	memory_barrier();
	for (;;) {
	}
#endif
}

void embac_panic_software(uint32_t reason, uint32_t detail, uintptr_t sp,
                          uint32_t lr) {
	record_begin(reason, detail);
	embac_panic_state.frame_sp = (uint32_t)sp;
	embac_panic_state.pc = lr & ~1u;
	embac_panic_state.lr = lr;
	trace_address(lr);
	trace_stack(sp);
	commit_and_finish();
}

void embac_panic_exception(uintptr_t frame_sp, uint32_t exc_return) {
	record_begin(EMBAC_PANIC_EXCEPTION, 0u);
	embac_panic_state.exc_return = exc_return;
	embac_panic_state.frame_sp = (uint32_t)frame_sp;

	const uint32_t stacking_error = CFSR_MSTKERR | CFSR_STKERR |
	                                CFSR_MUNSTKERR | CFSR_UNSTKERR |
	                                CFSR_MLSPERR | CFSR_LSPERR;
#if EMBAC_PANIC_HAS_CFSR || defined(EMBAC_HOST_TEST)
	const size_t frame_size =
	    ((exc_return & (1u << 4u)) ? 8u : 26u) * sizeof(uint32_t);
#else
	/* Armv6-M and Armv8-M Baseline have no FP extension (always 8-word frame).
	 */
	const size_t frame_size = 8u * sizeof(uint32_t);
#endif
	if (!(embac_panic_state.cfsr & stacking_error) &&
	    stack_range_valid(frame_sp, frame_size)) {
		const uint32_t* frame = (const uint32_t*)frame_sp;
		embac_panic_state.lr = frame[5];
		embac_panic_state.pc = frame[6];
		embac_panic_state.xpsr = frame[7];
		embac_panic_state.frame_valid = 1u;
		trace_address(embac_panic_state.pc);
		if (call_return_address(embac_panic_state.lr))
			trace_address(embac_panic_state.lr);
		const size_t pad =
		    (embac_panic_state.xpsr & (1u << 9u)) ? sizeof(uint32_t) : 0u;
		trace_stack(frame_sp + frame_size + pad);
	}
	commit_and_finish();
}

void embac_panic(uint32_t reason, uint32_t detail) {
	uintptr_t sp = 0u;
	uint32_t lr = 0u;
#if !defined(EMBAC_HOST_TEST) && defined(__arm__)
	__asm__ volatile("mov %0, sp" : "=r"(sp));
	lr = (uint32_t)(uintptr_t)__builtin_return_address(0);
#endif
	embac_panic_software(reason, detail, sp, lr);
}

#if !defined(EMBAC_HOST_TEST) && defined(__arm__)
static uint32_t panic_stack[128] __attribute__((aligned(8)));
static const uintptr_t panic_stack_top __attribute__((used)) =
    (uintptr_t)&panic_stack[128];

/* Universal Thumb-16 fault trampoline compatible with Armv6-M, Armv7-M,
 * Armv8-M Baseline, Armv8-M Mainline, and Armv8.1-M (Cortex-M0 through M85). */
__attribute__((naked)) void embac_panic_fault_handler(void) {
	__asm__ volatile(
	    "mov r1, lr                    \n"
	    "movs r2, #4                   \n"
	    "tst r1, r2                    \n"
	    "beq 1f                        \n"
	    "mrs r0, psp                   \n"
	    "b 2f                          \n"
	    "1:                            \n"
	    "mrs r0, msp                   \n"
	    "2:                            \n"
	    "ldr r2, =panic_stack_top      \n"
	    "ldr r2, [r2]                  \n"
	    "msr msp, r2                   \n"
	    "ldr r3, =embac_panic_exception\n"
	    "bx r3                         \n");
}
#endif
