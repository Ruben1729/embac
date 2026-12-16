/* Pin mapping for PCA10184 (nRF54LM20 DK) Hardware-in-the-Loop (HIL) tests. */
#ifndef EMBAC_HIL_BOARD_NRF54LM20_DK_H
#define EMBAC_HIL_BOARD_NRF54LM20_DK_H

#include <embac/device.h>

/* On-board user LEDs (PCA10184). */
#define HIL_LED0_PIN EMBAC_PIN_P1_22
#define HIL_LED1_PIN EMBAC_PIN_P1_25 /* PWM20 OUT0 */
#define HIL_LED2_PIN EMBAC_PIN_P1_27
#define HIL_LED3_PIN EMBAC_PIN_P1_28
#define HIL_LED_PIN HIL_LED0_PIN

/* Board Controller VCOM UART. */
#define HIL_VCOM_UART EMBAC_UARTE20
#define HIL_VCOM_TX EMBAC_PIN_P1_16
#define HIL_VCOM_RX EMBAC_PIN_P1_17

/* On-board MX25R6435F 64-Mbit QSPI/SPI NOR flash (JEDEC ID: C2 28 17). */
#define HIL_NOR_SPI EMBAC_SPIM00
#define HIL_NOR_SCK EMBAC_PIN_P2_01
#define HIL_NOR_MOSI EMBAC_PIN_P2_02
#define HIL_NOR_MISO EMBAC_PIN_P2_04
#define HIL_NOR_CS EMBAC_PIN_P2_05
#define HIL_NOR_RESET EMBAC_PIN_P2_00

/* Unused expansion pin for zero-wire GPIO and GPIOTE self-tests. */
#define HIL_SCRATCH_PIN EMBAC_PIN_P1_04

#endif
