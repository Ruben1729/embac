/* Internal PRIMASK critical-section helpers for runtime modules. */
#ifndef EMBAC_RUNTIME_CRITICAL_H
#define EMBAC_RUNTIME_CRITICAL_H

#include <stdint.h>

static inline uint32_t embac_rt_enter_critical(void) {
#if defined(__arm__) && !defined(EMBAC_HOST_TEST)
	uint32_t primask;
	__asm__ volatile("mrs %0, primask\n\t"
	                 "cpsid i\n\t"
	                 "dmb 0xF"
	                 : "=r"(primask)
	                 :
	                 : "memory");
	return primask;
#else
	return 0u;
#endif
}

static inline void embac_rt_exit_critical(uint32_t primask) {
#if defined(__arm__) && !defined(EMBAC_HOST_TEST)
	__asm__ volatile("dmb 0xF\n\t"
	                 "msr primask, %0"
	                 :
	                 : "r"(primask)
	                 : "memory");
#else
	(void)primask;
#endif
}

#endif
