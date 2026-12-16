#ifndef EMBAC_NRF_CHIP_H
#define EMBAC_NRF_CHIP_H
#if defined(EMBAC_DEVICE_NRF54LM20A)
#include <nrf.h>
#else
#error "Select exactly one supported Nordic device"
#endif
#ifdef EMBAC_HOST_TEST
#include "fake_nrf_registers.h"
#endif
#endif
