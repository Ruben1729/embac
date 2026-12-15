#ifndef EMBAC_STM32_CHIP_H
#define EMBAC_STM32_CHIP_H
#if defined(EMBAC_DEVICE_STM32G473CC) && defined(EMBAC_DEVICE_STM32WB35CE)
#error "Select one device per build directory"
#endif
#if defined(EMBAC_DEVICE_STM32G473CC)
#include "stm32g473xx.h"
#elif defined(EMBAC_DEVICE_STM32WB35CE)
#include "stm32wb35xx.h"
#else
#error "Select exactly one supported EMBAC_DEVICE"
#endif
#ifdef EMBAC_HOST_TEST
#include "fake_registers.h"
#endif
#endif
