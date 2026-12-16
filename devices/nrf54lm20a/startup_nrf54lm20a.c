/* C11 startup and full 306-entry Cortex-M33 vector table for nRF54LM20A. */
#include <nrf.h>
#include <nrf54l_erratas.h>
#include <stddef.h>
#include <stdint.h>
#include <system_nrf54l_approtect.h>

void* memset(void* dst, int value, size_t length) {
	volatile unsigned char* p = dst;
	for (size_t i = 0; i < length; ++i)
		p[i] = (unsigned char)value;
	return dst;
}
void* memcpy(void* dst, const void* src, size_t length) {
	unsigned char* out = dst;
	const unsigned char* in = src;
	for (size_t i = 0; i < length; ++i)
		out[i] = in[i];
	return dst;
}

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
extern int main(void);
extern void embac_panic_fault_handler(void);

volatile uint32_t embac_systick_ms;

void Default_Handler(void) {
	for (;;) {
	}
}

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

void SERIAL00_IRQHandler(void) WEAK_DEFAULT;
void SERIAL20_IRQHandler(void) WEAK_DEFAULT;
void SERIAL21_IRQHandler(void) WEAK_DEFAULT;
void SERIAL22_IRQHandler(void) WEAK_DEFAULT;
void GPIOTE20_0_IRQHandler(void) WEAK_DEFAULT;
void GPIOTE20_1_IRQHandler(void) WEAK_DEFAULT;
void GRTC_0_IRQHandler(void) WEAK_DEFAULT;
void SERIAL30_IRQHandler(void) WEAK_DEFAULT;

void SysTick_Handler(void) { embac_systick_ms = embac_systick_ms + 1u; }

void Reset_Handler(void) {
	/* Start KMU boot preparation, apply Errata 37, and open SWD AP-Protect */
	(void)NRF_KMU->STATUS;
	if (nrf54l_errata_37())
		*(volatile uint32_t*)((uintptr_t)NRF_TAD + 0x40Cu) = 1u;
	nrf54l_handle_approtect();

	/* Apply factory FICR analog, oscillator, and 2.4 GHz radio calibration trims */
	for (uint32_t i = 0u; i < FICR_TRIMCNF_MaxCount &&
	                      NRF_FICR_NS->TRIMCNF[i].ADDR != 0xFFFFFFFFUL &&
	                      NRF_FICR_NS->TRIMCNF[i].ADDR != 0x00000000UL;
	     ++i) {
		*(volatile uint32_t*)(uintptr_t)NRF_FICR_NS->TRIMCNF[i].ADDR =
		    NRF_FICR_NS->TRIMCNF[i].DATA;
	}
	if ((NRF_RESET->RESETREAS & RESET_RESETREAS_RESETPIN_Msk) != 0u)
		NRF_RESET->RESETREAS = ~RESET_RESETREAS_RESETPIN_Msk;

	/* Disable voltage glitch detector and ensure KMU finished boot prep */
	NRF_GLITCHDET->CONFIG =
	    (GLITCHDET_CONFIG_ENABLE_Disable << GLITCHDET_CONFIG_ENABLE_Pos);
	while (NRF_KMU->STATUS == KMU_STATUS_STATUS_Busy) {
	}

	/* Copy .data from RRAM to RAM */
	uint32_t* src = &_sidata;
	uint32_t* dst = &_sdata;
	while (dst < &_edata)
		*dst++ = *src++;
	/* Zero .bss */
	dst = &_sbss;
	while (dst < &_ebss)
		*dst++ = 0u;
	/* Enable FPU (CP10/CP11 full access) */
	*(volatile uint32_t*)0xE000ED88UL |= (0xFu << 20u);
	/* Configure SysTick for 1 ms tick at 64 MHz default clock */
	*(volatile uint32_t*)0xE000E014UL = 64000u - 1u;
	*(volatile uint32_t*)0xE000E018UL = 0u;
	*(volatile uint32_t*)0xE000E010UL = 7u; /* CLKSOURCE | TICKINT | ENABLE */

	(void)main();
	for (;;) {
	}
}

typedef union {
	void* stack;
	void (*handler)(void);
} embac_vector_t;

#define DEF {.handler = Default_Handler}
#define DEF2 DEF, DEF
#define DEF4 DEF2, DEF2
#define DEF5 DEF4, DEF
#define DEF8 DEF4, DEF4
#define DEF10 DEF8, DEF2
#define DEF16 DEF8, DEF8
#define DEF32 DEF16, DEF16

/* 16 core vectors + 290 external IRQs (0..289 up to VREGUSB_IRQn) = 306. */
__attribute__((section(".isr_vector"), used))
const embac_vector_t embac_nrf54lm20a_vectors[306] = {
    {.stack = &_estack},
    {.handler = Reset_Handler},
    {.handler = Default_Handler},           /* NMI */
    {.handler = embac_panic_fault_handler}, /* HardFault */
    {.handler = embac_panic_fault_handler}, /* MemManage */
    {.handler = embac_panic_fault_handler}, /* BusFault */
    {.handler = embac_panic_fault_handler}, /* UsageFault */
    {.handler = embac_panic_fault_handler}, /* SecureFault */
    {.handler = 0},
    {.handler = 0},
    {.handler = 0},
    {.handler = Default_Handler}, /* SVCall */
    {.handler = Default_Handler}, /* DebugMon */
    {.handler = 0},
    {.handler = Default_Handler}, /* PendSV */
    {.handler = SysTick_Handler},
    /* IRQ 0..76 (77 entries) */
    DEF32, DEF32, DEF10, DEF2, DEF,
    /* IRQ 77: SERIAL00 */
    {.handler = SERIAL00_IRQHandler},
    /* IRQ 78..197 (120 entries) */
    DEF32, DEF32, DEF32, DEF16, DEF8,
    /* IRQ 198..200: SERIAL20..22 */
    {.handler = SERIAL20_IRQHandler},
    {.handler = SERIAL21_IRQHandler},
    {.handler = SERIAL22_IRQHandler},
    /* IRQ 201..217 (17 entries) */
    DEF16, DEF,
    /* IRQ 218..219: GPIOTE20_0..1 */
    {.handler = GPIOTE20_0_IRQHandler},
    {.handler = GPIOTE20_1_IRQHandler},
    /* IRQ 220..225 (6 entries) */
    DEF4, DEF2,
    /* IRQ 226: GRTC_0 */
    {.handler = GRTC_0_IRQHandler},
    /* IRQ 227..259 (33 entries) */
    DEF32, DEF,
    /* IRQ 260: SERIAL30 */
    {.handler = SERIAL30_IRQHandler},
    /* IRQ 261..289 (29 entries) */
    DEF16, DEF8, DEF5};

_Static_assert(sizeof(embac_nrf54lm20a_vectors) == 306u * sizeof(embac_vector_t),
               "Vector table must contain 306 entries");
