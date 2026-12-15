#include "fake_nrf_registers.h"

#include <string.h>

NRF_GPIO_Type embac_fake_nrf_p0, embac_fake_nrf_p1, embac_fake_nrf_p2,
    embac_fake_nrf_p3;
NRF_CLOCK_Type embac_fake_nrf_clock;
NRF_OSCILLATORS_Type embac_fake_nrf_oscillators;
NRF_UARTE_Type embac_fake_nrf_uarte00, embac_fake_nrf_uarte20,
    embac_fake_nrf_uarte21, embac_fake_nrf_uarte22, embac_fake_nrf_uarte30;
NRF_TWI_Type embac_fake_nrf_twi20, embac_fake_nrf_twi21, embac_fake_nrf_twi22,
    embac_fake_nrf_twi30;
NRF_GPIOTE_Type embac_fake_nrf_gpiote20;
bool embac_nrf_test_irq_enabled[320];
void (*embac_nrf_test_poll_hook)(void);

void embac_nrf_test_reset(void) {
	memset(&embac_fake_nrf_p0, 0, sizeof(embac_fake_nrf_p0));
	memset(&embac_fake_nrf_p1, 0, sizeof(embac_fake_nrf_p1));
	memset(&embac_fake_nrf_p2, 0, sizeof(embac_fake_nrf_p2));
	memset(&embac_fake_nrf_p3, 0, sizeof(embac_fake_nrf_p3));
	memset(&embac_fake_nrf_clock, 0, sizeof(embac_fake_nrf_clock));
	memset(&embac_fake_nrf_oscillators, 0, sizeof(embac_fake_nrf_oscillators));
	memset(&embac_fake_nrf_uarte00, 0, sizeof(embac_fake_nrf_uarte00));
	memset(&embac_fake_nrf_uarte20, 0, sizeof(embac_fake_nrf_uarte20));
	memset(&embac_fake_nrf_uarte21, 0, sizeof(embac_fake_nrf_uarte21));
	memset(&embac_fake_nrf_uarte22, 0, sizeof(embac_fake_nrf_uarte22));
	memset(&embac_fake_nrf_uarte30, 0, sizeof(embac_fake_nrf_uarte30));
	memset(&embac_fake_nrf_twi20, 0, sizeof(embac_fake_nrf_twi20));
	memset(&embac_fake_nrf_twi21, 0, sizeof(embac_fake_nrf_twi21));
	memset(&embac_fake_nrf_twi22, 0, sizeof(embac_fake_nrf_twi22));
	memset(&embac_fake_nrf_twi30, 0, sizeof(embac_fake_nrf_twi30));
	memset(&embac_fake_nrf_gpiote20, 0, sizeof(embac_fake_nrf_gpiote20));
	memset(embac_nrf_test_irq_enabled, 0, sizeof(embac_nrf_test_irq_enabled));
	embac_nrf_test_poll_hook = NULL;
}

void embac_nrf_test_poll(void) {
	if (embac_nrf_test_poll_hook)
		embac_nrf_test_poll_hook();
}
