#include "fake_nrf_registers.h"

#include <string.h>

NRF_GPIO_Type embac_fake_nrf_p0, embac_fake_nrf_p1, embac_fake_nrf_p2,
    embac_fake_nrf_p3;
NRF_CLOCK_Type embac_fake_nrf_clock;
NRF_OSCILLATORS_Type embac_fake_nrf_oscillators;
NRF_UARTE_Type embac_fake_nrf_uarte00, embac_fake_nrf_uarte20,
    embac_fake_nrf_uarte21, embac_fake_nrf_uarte22, embac_fake_nrf_uarte30;
embac_fake_nrf_twi_t embac_fake_nrf_twi20, embac_fake_nrf_twi21,
    embac_fake_nrf_twi22, embac_fake_nrf_twi30;
NRF_SPIM_Type embac_fake_nrf_spim00, embac_fake_nrf_spim20,
    embac_fake_nrf_spim21, embac_fake_nrf_spim22, embac_fake_nrf_spim30;
NRF_PWM_Type embac_fake_nrf_pwm20, embac_fake_nrf_pwm21;
NRF_SAADC_Type embac_fake_nrf_saadc;
int16_t embac_fake_nrf_saadc_sample;
NRF_WDT_Type embac_fake_nrf_wdt30;
NRF_RRAMC_Type embac_fake_nrf_rramc;
_Alignas(4) uint8_t embac_fake_nrf_rram_mem[16384];
NRF_GPIOTE_Type embac_fake_nrf_gpiote20;
NRF_GRTC_Type embac_fake_nrf_grtc;
bool embac_nrf_test_irq_enabled[320];
void (*embac_nrf_test_poll_hook)(void);

void embac_nrf_test_reset(void) {
	memset(&embac_fake_nrf_p0, 0, sizeof(embac_fake_nrf_p0));
	memset(&embac_fake_nrf_p1, 0, sizeof(embac_fake_nrf_p1));
	memset(&embac_fake_nrf_p2, 0, sizeof(embac_fake_nrf_p2));
	memset(&embac_fake_nrf_p3, 0, sizeof(embac_fake_nrf_p3));
	memset(&embac_fake_nrf_clock, 0, sizeof(embac_fake_nrf_clock));
	memset(&embac_fake_nrf_oscillators, 0, sizeof(embac_fake_nrf_oscillators));
	embac_fake_nrf_oscillators.PLL.FREQ = OSCILLATORS_PLL_FREQ_FREQ_CK64M;
	EMBAC_FAKE_REG_WRITE(embac_fake_nrf_oscillators.PLL.CURRENTFREQ,
	                     OSCILLATORS_PLL_CURRENTFREQ_CURRENTFREQ_CK64M);
	memset(&embac_fake_nrf_uarte00, 0, sizeof(embac_fake_nrf_uarte00));
	memset(&embac_fake_nrf_uarte20, 0, sizeof(embac_fake_nrf_uarte20));
	memset(&embac_fake_nrf_uarte21, 0, sizeof(embac_fake_nrf_uarte21));
	memset(&embac_fake_nrf_uarte22, 0, sizeof(embac_fake_nrf_uarte22));
	memset(&embac_fake_nrf_uarte30, 0, sizeof(embac_fake_nrf_uarte30));
	memset(&embac_fake_nrf_twi20, 0, sizeof(embac_fake_nrf_twi20));
	memset(&embac_fake_nrf_twi21, 0, sizeof(embac_fake_nrf_twi21));
	memset(&embac_fake_nrf_twi22, 0, sizeof(embac_fake_nrf_twi22));
	memset(&embac_fake_nrf_twi30, 0, sizeof(embac_fake_nrf_twi30));
	memset(&embac_fake_nrf_spim00, 0, sizeof(embac_fake_nrf_spim00));
	memset(&embac_fake_nrf_spim20, 0, sizeof(embac_fake_nrf_spim20));
	memset(&embac_fake_nrf_spim21, 0, sizeof(embac_fake_nrf_spim21));
	memset(&embac_fake_nrf_spim22, 0, sizeof(embac_fake_nrf_spim22));
	memset(&embac_fake_nrf_spim30, 0, sizeof(embac_fake_nrf_spim30));
	memset(&embac_fake_nrf_pwm20, 0, sizeof(embac_fake_nrf_pwm20));
	memset(&embac_fake_nrf_pwm21, 0, sizeof(embac_fake_nrf_pwm21));
	memset(&embac_fake_nrf_saadc, 0, sizeof(embac_fake_nrf_saadc));
	embac_fake_nrf_saadc_sample = 0;
	memset(&embac_fake_nrf_wdt30, 0, sizeof(embac_fake_nrf_wdt30));
	memset(&embac_fake_nrf_rramc, 0, sizeof(embac_fake_nrf_rramc));
	EMBAC_FAKE_REG_WRITE(embac_fake_nrf_rramc.READY, RRAMC_READY_READY_Msk);
	EMBAC_FAKE_REG_WRITE(embac_fake_nrf_rramc.READYNEXT,
	                     RRAMC_READYNEXT_READYNEXT_Msk);
	memset(embac_fake_nrf_rram_mem, 0xff, sizeof(embac_fake_nrf_rram_mem));
	memset(&embac_fake_nrf_gpiote20, 0, sizeof(embac_fake_nrf_gpiote20));
	memset(&embac_fake_nrf_grtc, 0, sizeof(embac_fake_nrf_grtc));
	memset(embac_nrf_test_irq_enabled, 0, sizeof(embac_nrf_test_irq_enabled));
	embac_nrf_test_poll_hook = NULL;
}

void embac_nrf_test_poll(void) {
	if (embac_nrf_test_poll_hook)
		embac_nrf_test_poll_hook();
}
