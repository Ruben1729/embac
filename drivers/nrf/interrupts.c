#include "internal.h"

#if defined(EMBAC_DEFAULT_IRQ_HANDLERS) && !defined(EMBAC_HOST_TEST)
void embac_nrf_vectors_link(void) {}
void UARTE00_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_UARTE00_IRQn);
}
void SERIAL20_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_SERIAL20_IRQn);
}
void SERIAL21_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_SERIAL21_IRQn);
}
void SERIAL22_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_SERIAL22_IRQn);
}
void SERIAL30_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_SERIAL30_IRQn);
}
void GPIOTE20_0_IRQHandler(void) {
	embac_nrf_dispatch_irq(NRF54LM20_GPIOTE20_0_IRQn);
}
#else
void embac_nrf_vectors_link(void) {}
#endif
