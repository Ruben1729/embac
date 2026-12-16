#ifndef EMBAC_FAKE_NRF_REGISTERS_H
#define EMBAC_FAKE_NRF_REGISTERS_H
#include <stdbool.h>
#include <stdint.h>

#include "nrf54lm20a_regs.h"

extern NRF_GPIO_Type embac_fake_nrf_p0, embac_fake_nrf_p1, embac_fake_nrf_p2,
    embac_fake_nrf_p3;
extern NRF_CLOCK_Type embac_fake_nrf_clock;
extern NRF_OSCILLATORS_Type embac_fake_nrf_oscillators;
extern NRF_UARTE_Type embac_fake_nrf_uarte00, embac_fake_nrf_uarte20,
    embac_fake_nrf_uarte21, embac_fake_nrf_uarte22, embac_fake_nrf_uarte30;
extern NRF_TWI_Type embac_fake_nrf_twi20, embac_fake_nrf_twi21,
    embac_fake_nrf_twi22, embac_fake_nrf_twi30;
extern NRF_SPIM_Type embac_fake_nrf_spim00, embac_fake_nrf_spim20,
    embac_fake_nrf_spim21, embac_fake_nrf_spim22, embac_fake_nrf_spim30;
extern NRF_PWM_Type embac_fake_nrf_pwm20, embac_fake_nrf_pwm21;
extern NRF_SAADC_Type embac_fake_nrf_saadc;
extern NRF_WDT_Type embac_fake_nrf_wdt30;
extern NRF_RRAMC_Type embac_fake_nrf_rramc;
extern uint8_t embac_fake_nrf_rram_mem[16384];
extern NRF_GPIOTE_Type embac_fake_nrf_gpiote20;
extern bool embac_nrf_test_irq_enabled[320];
extern void (*embac_nrf_test_poll_hook)(void);

void embac_nrf_test_reset(void);
void embac_nrf_test_poll(void);

#define NRF_P0 (&embac_fake_nrf_p0)
#define NRF_P1 (&embac_fake_nrf_p1)
#define NRF_P2 (&embac_fake_nrf_p2)
#define NRF_P3 (&embac_fake_nrf_p3)
#define NRF_CLOCK (&embac_fake_nrf_clock)
#define NRF_OSCILLATORS (&embac_fake_nrf_oscillators)
#define NRF_UARTE00 (&embac_fake_nrf_uarte00)
#define NRF_UARTE20 (&embac_fake_nrf_uarte20)
#define NRF_UARTE21 (&embac_fake_nrf_uarte21)
#define NRF_UARTE22 (&embac_fake_nrf_uarte22)
#define NRF_UARTE30 (&embac_fake_nrf_uarte30)
#define NRF_TWI20 (&embac_fake_nrf_twi20)
#define NRF_TWI21 (&embac_fake_nrf_twi21)
#define NRF_TWI22 (&embac_fake_nrf_twi22)
#define NRF_TWI30 (&embac_fake_nrf_twi30)
#define NRF_SPIM00 (&embac_fake_nrf_spim00)
#define NRF_SPIM20 (&embac_fake_nrf_spim20)
#define NRF_SPIM21 (&embac_fake_nrf_spim21)
#define NRF_SPIM22 (&embac_fake_nrf_spim22)
#define NRF_SPIM30 (&embac_fake_nrf_spim30)
#define NRF_PWM20 (&embac_fake_nrf_pwm20)
#define NRF_PWM21 (&embac_fake_nrf_pwm21)
#define NRF_SAADC (&embac_fake_nrf_saadc)
#define NRF_WDT30 (&embac_fake_nrf_wdt30)
#define NRF_RRAMC (&embac_fake_nrf_rramc)
#define NRF_GPIOTE20 (&embac_fake_nrf_gpiote20)
#endif
