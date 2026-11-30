#ifndef STMINI_STM32_CHIP_H
#define STMINI_STM32_CHIP_H
#if defined(STMINI_DEVICE_STM32G473CC) && defined(STMINI_DEVICE_STM32WB35CE)
#error "Select one device per build directory"
#endif
#if defined(STMINI_DEVICE_STM32G473CC)
#include "stm32g473xx.h"
#elif defined(STMINI_DEVICE_STM32WB35CE)
#include "stm32wb35xx.h"
#else
#error "Select exactly one supported STMINI_DEVICE"
#endif
#ifdef STMINI_HOST_TEST
#include "fake_registers.h"
#endif
#endif
