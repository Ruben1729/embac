/* Minimal C11 startup and vector table for nRF54LM20A (Cortex-M33). */
#include <stddef.h>
#include <stdint.h>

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

void SysTick_Handler(void) { embac_systick_ms = embac_systick_ms + 1u; }

void Reset_Handler(void) {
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

__attribute__((section(".isr_vector"), used))
const embac_vector_t embac_nrf54lm20a_vectors[16] = {
    {.stack = &_estack},
    {.handler = Reset_Handler},
    {.handler = Default_Handler},
    {.handler = embac_panic_fault_handler}, /* HardFault */
    {.handler = embac_panic_fault_handler}, /* MemManage */
    {.handler = embac_panic_fault_handler}, /* BusFault */
    {.handler = embac_panic_fault_handler}, /* UsageFault */
    {.handler = embac_panic_fault_handler}, /* SecureFault */
    {.handler = 0},
    {.handler = 0},
    {.handler = 0},
    {.handler = Default_Handler},
    {.handler = Default_Handler},
    {.handler = 0},
    {.handler = Default_Handler},
    {.handler = SysTick_Handler}};
