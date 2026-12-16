/* Pin mapping for nRF54LM20 DK Hardware-in-the-Loop (HIL) tests. */
#ifndef EMBAC_HIL_BOARD_NRF54LM20_DK_H
#define EMBAC_HIL_BOARD_NRF54LM20_DK_H

#include <embac/device.h>

/* Status LED pin (zero-wire suite). */
#define HIL_LED_PIN EMBAC_PIN_P1_10

/* Optional jumper-wire loopback pairs (for Phase 3 loopback suite):
 *   GPIO->EXTI: P1.04 -> P1.05
 *   UART TX->RX: P1.06 -> P1.07 (UARTE20)
 *   SPI MOSI->MISO: P1.08 -> P1.09 (SPIM21, SCK on P1.11)
 *   I2C TWIM20<->TWIS21: P1.12 <-> P1.14 (SCL), P1.13 <-> P1.15 (SDA) */
#define HIL_LOOP_GPIO_OUT EMBAC_PIN_P1_04
#define HIL_LOOP_EXTI_IN EMBAC_PIN_P1_05
#define HIL_LOOP_UART EMBAC_UARTE20
#define HIL_LOOP_UART_TX EMBAC_PIN_P1_06
#define HIL_LOOP_UART_RX EMBAC_PIN_P1_07

#endif
