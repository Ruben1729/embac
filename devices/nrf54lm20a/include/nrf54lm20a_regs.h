/* Direct register definitions for the Nordic nRF54LM20A application core
 * (Cortex-M33, 128 MHz, 512 KiB SRAM, 4 GPIO ports, EasyDMA UARTE/TWIM/TWIS).
 * Secure-alias base addresses are used by default; override via host fixtures
 * when EMBAC_HOST_TEST is defined. */
#ifndef EMBAC_NRF54LM20A_REGS_H
#define EMBAC_NRF54LM20A_REGS_H

#include <stdint.h>

typedef struct {
	volatile uint32_t OUT;
	volatile uint32_t OUTSET;
	volatile uint32_t OUTCLR;
	volatile uint32_t IN;
	volatile uint32_t DIR;
	volatile uint32_t DIRSET;
	volatile uint32_t DIRCLR;
	volatile uint32_t LATCH;
	volatile uint32_t DETECTMODE;
	volatile uint32_t PIN_CNF[32];
} NRF_GPIO_Type;

/* GPIO PIN_CNF bit fields */
#define NRF_GPIO_CNF_DIR_Pos 0u
#define NRF_GPIO_CNF_DIR_Input (0u << NRF_GPIO_CNF_DIR_Pos)
#define NRF_GPIO_CNF_DIR_Output (1u << NRF_GPIO_CNF_DIR_Pos)
#define NRF_GPIO_CNF_INPUT_Pos 1u
#define NRF_GPIO_CNF_INPUT_Connect (0u << NRF_GPIO_CNF_INPUT_Pos)
#define NRF_GPIO_CNF_INPUT_Disconnect (1u << NRF_GPIO_CNF_INPUT_Pos)
#define NRF_GPIO_CNF_PULL_Pos 2u
#define NRF_GPIO_CNF_PULL_Disabled (0u << NRF_GPIO_CNF_PULL_Pos)
#define NRF_GPIO_CNF_PULL_Pulldown (1u << NRF_GPIO_CNF_PULL_Pos)
#define NRF_GPIO_CNF_PULL_Pullup (3u << NRF_GPIO_CNF_PULL_Pos)
#define NRF_GPIO_CNF_DRIVE_Pos 8u
#define NRF_GPIO_CNF_DRIVE_S0S1 (0u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_H0S1 (1u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_S0H1 (2u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_H0H1 (3u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_D0S1 (4u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_D0H1 (5u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_S0D1 (6u << NRF_GPIO_CNF_DRIVE_Pos)
#define NRF_GPIO_CNF_DRIVE_H0D1 (7u << NRF_GPIO_CNF_DRIVE_Pos)

typedef struct {
	volatile uint32_t TASKS_XOSTART;
	volatile uint32_t TASKS_XOSTOP;
	volatile uint32_t TASKS_LFCLKSTART;
	volatile uint32_t TASKS_LFCLKSTOP;
	volatile uint32_t EVENTS_XOSTARTED;
	volatile uint32_t EVENTS_LFCLKSTARTED;
	volatile uint32_t XO_STAT;
	volatile uint32_t LFCLK_SRC;
	volatile uint32_t LFCLK_STAT;
} NRF_CLOCK_Type;

#define NRF_CLOCK_STAT_RUNNING (1u << 16u)
#define NRF_CLOCK_LFCLK_SRC_LFRC 0u
#define NRF_CLOCK_LFCLK_SRC_LFXO 1u

typedef struct {
	volatile uint32_t PLL_FREQ;
} NRF_OSCILLATORS_Type;

#define NRF_OSC_PLL_FREQ_64M 0u
#define NRF_OSC_PLL_FREQ_128M 1u

typedef struct {
	volatile uint32_t PTR;
	volatile uint32_t MAXCNT;
	volatile uint32_t AMOUNT;
} NRF_EASYDMA_CHAN_Type;

typedef struct {
	volatile uint32_t TASKS_DMA_TX_START;
	volatile uint32_t TASKS_DMA_TX_STOP;
	volatile uint32_t TASKS_DMA_RX_START;
	volatile uint32_t TASKS_DMA_RX_STOP;
	volatile uint32_t EVENTS_DMA_TX_END;
	volatile uint32_t EVENTS_DMA_RX_END;
	volatile uint32_t EVENTS_ERROR;
	volatile uint32_t EVENTS_TXSTOPPED;
	volatile uint32_t EVENTS_RXTO;
	volatile uint32_t INTENSET;
	volatile uint32_t INTENCLR;
	volatile uint32_t ERRORSRC;
	volatile uint32_t ENABLE;
	struct {
		volatile uint32_t TXD;
		volatile uint32_t RXD;
		volatile uint32_t RTS;
		volatile uint32_t CTS;
	} PSEL;
	volatile uint32_t BAUDRATE;
	volatile uint32_t CONFIG;
	struct {
		NRF_EASYDMA_CHAN_Type TX;
		NRF_EASYDMA_CHAN_Type RX;
	} DMA;
} NRF_UARTE_Type;

#define NRF_UARTE_ENABLE_Disabled 0u
#define NRF_UARTE_ENABLE_Enabled 8u
#define NRF_UARTE_INTEN_ERROR (1u << 9u)
#define NRF_UARTE_INTEN_RXTO (1u << 17u)
#define NRF_UARTE_INTEN_TXSTOPPED (1u << 22u)
#define NRF_UARTE_INTEN_ENDRX (1u << 4u)
#define NRF_UARTE_INTEN_ENDTX (1u << 8u)
#define NRF_UARTE_CONFIG_HWFC (1u << 0u)
#define NRF_UARTE_CONFIG_PARITY_EVEN (7u << 1u)
#define NRF_UARTE_CONFIG_PARITY_ODD ((7u << 1u) | (1u << 8u))
#define NRF_UARTE_CONFIG_STOP_2 (1u << 4u)
#define NRF_UARTE_ERROR_OVERRUN (1u << 0u)
#define NRF_UARTE_ERROR_PARITY (1u << 1u)
#define NRF_UARTE_ERROR_FRAMING (1u << 2u)
#define NRF_UARTE_ERROR_BREAK (1u << 3u)
#define NRF_PSEL_DISCONNECTED 0x80000000u

typedef struct {
	volatile uint32_t TASKS_DMA_TX_START;
	volatile uint32_t TASKS_DMA_RX_START;
	volatile uint32_t TASKS_STOP;
	volatile uint32_t TASKS_PREPARERX;
	volatile uint32_t TASKS_PREPARETX;
	volatile uint32_t EVENTS_STOPPED;
	volatile uint32_t EVENTS_ERROR;
	volatile uint32_t EVENTS_LASTTX;
	volatile uint32_t EVENTS_LASTRX;
	volatile uint32_t EVENTS_READ;
	volatile uint32_t EVENTS_WRITE;
	volatile uint32_t INTENSET;
	volatile uint32_t INTENCLR;
	volatile uint32_t ERRORSRC;
	volatile uint32_t ENABLE;
	struct {
		volatile uint32_t SCL;
		volatile uint32_t SDA;
	} PSEL;
	volatile uint32_t FREQUENCY;
	volatile uint32_t ADDRESS;
	volatile uint32_t ORC;
	struct {
		NRF_EASYDMA_CHAN_Type TX;
		NRF_EASYDMA_CHAN_Type RX;
	} DMA;
} NRF_TWI_Type;

#define NRF_TWI_ENABLE_Disabled 0u
#define NRF_TWI_ENABLE_TWIM 6u
#define NRF_TWI_ENABLE_TWIS 9u
#define NRF_TWI_ERROR_OVERRUN (1u << 0u)
#define NRF_TWI_ERROR_ANACK (1u << 1u)
#define NRF_TWI_ERROR_DNACK (1u << 2u)
#define NRF_TWI_INTEN_STOPPED (1u << 1u)
#define NRF_TWI_INTEN_ERROR (1u << 9u)
#define NRF_TWI_INTEN_READ (1u << 26u)
#define NRF_TWI_INTEN_WRITE (1u << 25u)
#define NRF_TWI_FREQ_100K 0x01980000u
#define NRF_TWI_FREQ_250K 0x04000000u
#define NRF_TWI_FREQ_400K 0x06400000u
#define NRF_TWI_FREQ_1000K 0x0ff00000u

typedef struct {
	volatile uint32_t EVENTS_IN[8];
	volatile uint32_t INTENSET0;
	volatile uint32_t INTENCLR0;
	volatile uint32_t CONFIG[8];
} NRF_GPIOTE_Type;

#define NRF_GPIOTE_CONFIG_MODE_Disabled 0u
#define NRF_GPIOTE_CONFIG_MODE_Event 1u
#define NRF_GPIOTE_CONFIG_PSEL_Pos 4u
#define NRF_GPIOTE_CONFIG_POLARITY_Pos 16u
#define NRF_GPIOTE_CONFIG_POLARITY_LoToHi (1u << NRF_GPIOTE_CONFIG_POLARITY_Pos)
#define NRF_GPIOTE_CONFIG_POLARITY_HiToLo (2u << NRF_GPIOTE_CONFIG_POLARITY_Pos)
#define NRF_GPIOTE_CONFIG_POLARITY_Toggle (3u << NRF_GPIOTE_CONFIG_POLARITY_Pos)

/* nRF54LM20A IRQ numbers (application core NVIC) */
enum {
	NRF54LM20_UARTE00_IRQn = 74u,
	NRF54LM20_SERIAL20_IRQn = 198u,
	NRF54LM20_SERIAL21_IRQn = 199u,
	NRF54LM20_SERIAL22_IRQn = 200u,
	NRF54LM20_GPIOTE20_0_IRQn = 218u,
	NRF54LM20_SERIAL30_IRQn = 260u,
	NRF54LM20_GPIOTE30_0_IRQn = 268u
};

#ifndef EMBAC_HOST_TEST
#define NRF_P0 ((NRF_GPIO_Type*)0x5010A000UL)
#define NRF_P1 ((NRF_GPIO_Type*)0x500D8200UL)
#define NRF_P2 ((NRF_GPIO_Type*)0x50050400UL)
#define NRF_P3 ((NRF_GPIO_Type*)0x500D8600UL)
#define NRF_CLOCK ((NRF_CLOCK_Type*)0x5010E000UL)
#define NRF_OSCILLATORS ((NRF_OSCILLATORS_Type*)0x50120000UL)
#define NRF_UARTE00 ((NRF_UARTE_Type*)0x5004A000UL)
#define NRF_UARTE20 ((NRF_UARTE_Type*)0x500C6000UL)
#define NRF_UARTE21 ((NRF_UARTE_Type*)0x500C7000UL)
#define NRF_UARTE22 ((NRF_UARTE_Type*)0x500C8000UL)
#define NRF_UARTE30 ((NRF_UARTE_Type*)0x50104000UL)
#define NRF_TWI20 ((NRF_TWI_Type*)0x500C6000UL)
#define NRF_TWI21 ((NRF_TWI_Type*)0x500C7000UL)
#define NRF_TWI22 ((NRF_TWI_Type*)0x500C8000UL)
#define NRF_TWI30 ((NRF_TWI_Type*)0x50104000UL)
#define NRF_GPIOTE20 ((NRF_GPIOTE_Type*)0x500DA000UL)
#endif

#endif
