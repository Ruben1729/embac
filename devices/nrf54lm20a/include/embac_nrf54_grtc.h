/* GRTC 1 MHz timebase and WFI compare-wakeup driver for nRF54LM20A. */
#ifndef EMBAC_NRF54_GRTC_H
#define EMBAC_NRF54_GRTC_H

#include <stdint.h>

void embac_nrf_grtc_init(void);
uint64_t embac_nrf_grtc_now_us(void);
uint32_t embac_nrf_grtc_now_ms(void* user);
void embac_nrf_grtc_sleep_us(uint32_t us);
void embac_nrf_grtc_wfi_ms(uint32_t max_ms);

#endif
