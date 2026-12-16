#ifndef EMBAC_FAKE_NRF_REGISTERS_H
#define EMBAC_FAKE_NRF_REGISTERS_H
#include <nrf.h>
#include <stdbool.h>
#include <stdint.h>

typedef union {
	NRF_TWIM_Type twim;
	NRF_TWIS_Type twis;
} embac_fake_nrf_twi_t;

extern NRF_GPIO_Type embac_fake_nrf_p0, embac_fake_nrf_p1, embac_fake_nrf_p2,
    embac_fake_nrf_p3;
extern NRF_CLOCK_Type embac_fake_nrf_clock;
extern NRF_OSCILLATORS_Type embac_fake_nrf_oscillators;
extern NRF_UARTE_Type embac_fake_nrf_uarte00, embac_fake_nrf_uarte20,
    embac_fake_nrf_uarte21, embac_fake_nrf_uarte22, embac_fake_nrf_uarte30;
extern embac_fake_nrf_twi_t embac_fake_nrf_twi20, embac_fake_nrf_twi21,
    embac_fake_nrf_twi22, embac_fake_nrf_twi30;
extern NRF_SPIM_Type embac_fake_nrf_spim00, embac_fake_nrf_spim20,
    embac_fake_nrf_spim21, embac_fake_nrf_spim22, embac_fake_nrf_spim30;
extern NRF_PWM_Type embac_fake_nrf_pwm20, embac_fake_nrf_pwm21;
extern NRF_SAADC_Type embac_fake_nrf_saadc;
extern int16_t embac_fake_nrf_saadc_sample;
extern NRF_WDT_Type embac_fake_nrf_wdt30;
extern NRF_RRAMC_Type embac_fake_nrf_rramc;
extern uint8_t embac_fake_nrf_rram_mem[16384];
extern NRF_GPIOTE_Type embac_fake_nrf_gpiote20;
extern NRF_GRTC_Type embac_fake_nrf_grtc;
extern bool embac_nrf_test_irq_enabled[320];
extern void (*embac_nrf_test_poll_hook)(void);

void embac_nrf_test_reset(void);
void embac_nrf_test_poll(void);

#define EMBAC_FAKE_REG_WRITE(reg, val) \
	(*(volatile uint32_t*)(uintptr_t)&(reg) = (uint32_t)(val))

#undef NRF_P0
#define NRF_P0 (&embac_fake_nrf_p0)
#undef NRF_P1
#define NRF_P1 (&embac_fake_nrf_p1)
#undef NRF_P2
#define NRF_P2 (&embac_fake_nrf_p2)
#undef NRF_P3
#define NRF_P3 (&embac_fake_nrf_p3)
#undef NRF_CLOCK
#define NRF_CLOCK (&embac_fake_nrf_clock)
#undef NRF_OSCILLATORS
#define NRF_OSCILLATORS (&embac_fake_nrf_oscillators)
#undef NRF_UARTE00
#define NRF_UARTE00 (&embac_fake_nrf_uarte00)
#undef NRF_UARTE20
#define NRF_UARTE20 (&embac_fake_nrf_uarte20)
#undef NRF_UARTE21
#define NRF_UARTE21 (&embac_fake_nrf_uarte21)
#undef NRF_UARTE22
#define NRF_UARTE22 (&embac_fake_nrf_uarte22)
#undef NRF_UARTE30
#define NRF_UARTE30 (&embac_fake_nrf_uarte30)
#undef NRF_TWIM20
#define NRF_TWIM20 (&embac_fake_nrf_twi20.twim)
#undef NRF_TWIM21
#define NRF_TWIM21 (&embac_fake_nrf_twi21.twim)
#undef NRF_TWIM22
#define NRF_TWIM22 (&embac_fake_nrf_twi22.twim)
#undef NRF_TWIM30
#define NRF_TWIM30 (&embac_fake_nrf_twi30.twim)
#undef NRF_TWIS20
#define NRF_TWIS20 (&embac_fake_nrf_twi20.twis)
#undef NRF_TWIS21
#define NRF_TWIS21 (&embac_fake_nrf_twi21.twis)
#undef NRF_TWIS22
#define NRF_TWIS22 (&embac_fake_nrf_twi22.twis)
#undef NRF_TWIS30
#define NRF_TWIS30 (&embac_fake_nrf_twi30.twis)
#undef NRF_SPIM00
#define NRF_SPIM00 (&embac_fake_nrf_spim00)
#undef NRF_SPIM20
#define NRF_SPIM20 (&embac_fake_nrf_spim20)
#undef NRF_SPIM21
#define NRF_SPIM21 (&embac_fake_nrf_spim21)
#undef NRF_SPIM22
#define NRF_SPIM22 (&embac_fake_nrf_spim22)
#undef NRF_SPIM30
#define NRF_SPIM30 (&embac_fake_nrf_spim30)
#undef NRF_PWM20
#define NRF_PWM20 (&embac_fake_nrf_pwm20)
#undef NRF_PWM21
#define NRF_PWM21 (&embac_fake_nrf_pwm21)
#undef NRF_SAADC
#define NRF_SAADC (&embac_fake_nrf_saadc)
#undef NRF_WDT30
#define NRF_WDT30 (&embac_fake_nrf_wdt30)
#undef NRF_RRAMC
#define NRF_RRAMC (&embac_fake_nrf_rramc)
#undef NRF_GPIOTE20
#define NRF_GPIOTE20 (&embac_fake_nrf_gpiote20)
#undef NRF_GRTC
#define NRF_GRTC (&embac_fake_nrf_grtc)
#endif
