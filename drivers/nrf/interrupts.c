#include "internal.h"

#if defined(EMBAC_DEFAULT_IRQ_HANDLERS) && !defined(EMBAC_HOST_TEST)
void embac_nrf_vectors_link(void) {}
void SERIAL00_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)SERIAL00_IRQn);
}
void SERIAL20_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)SERIAL20_IRQn);
}
void SERIAL21_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)SERIAL21_IRQn);
}
void SERIAL22_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)SERIAL22_IRQn);
}
void SERIAL30_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)SERIAL30_IRQn);
}
void GPIOTE20_0_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)GPIOTE20_0_IRQn);
}
void GPIOTE20_1_IRQHandler(void) {
	embac_nrf_dispatch_irq((uint16_t)GPIOTE20_1_IRQn);
}
#else
void embac_nrf_vectors_link(void) {}
#endif
