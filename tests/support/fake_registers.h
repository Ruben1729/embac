#ifndef STMINI_FAKE_REGISTERS_H
#define STMINI_FAKE_REGISTERS_H
#include <stdbool.h>
extern RCC_TypeDef stmini_test_rcc;
extern PWR_TypeDef stmini_test_pwr;
extern FLASH_TypeDef stmini_test_flash;
extern GPIO_TypeDef stmini_test_gpio[8];
extern USART_TypeDef stmini_test_uart[2];
extern I2C_TypeDef stmini_test_i2c[3];
extern DMA_TypeDef stmini_test_dma[2];
extern DMA_Channel_TypeDef stmini_test_dma_channels[16];
extern DMAMUX_Channel_TypeDef stmini_test_mux[16];
extern EXTI_TypeDef stmini_test_exti;
extern SYSCFG_TypeDef stmini_test_syscfg;
extern bool stmini_test_irq_enabled[128];
extern bool stmini_test_clocks_ready, stmini_test_uart_auto_tx;
extern void (*stmini_test_poll_hook)(void);
void stmini_test_poll(void);
void stmini_test_reset(void);
#undef RCC
#define RCC (&stmini_test_rcc)
#undef PWR
#define PWR (&stmini_test_pwr)
#undef FLASH
#define FLASH (&stmini_test_flash)
#undef EXTI
#define EXTI (&stmini_test_exti)
#undef SYSCFG
#define SYSCFG (&stmini_test_syscfg)
#undef GPIOA
#define GPIOA (&stmini_test_gpio[0])
#undef GPIOB
#define GPIOB (&stmini_test_gpio[1])
#undef GPIOC
#define GPIOC (&stmini_test_gpio[2])
#undef GPIOD
#define GPIOD (&stmini_test_gpio[3])
#undef GPIOE
#define GPIOE (&stmini_test_gpio[4])
#undef GPIOF
#define GPIOF (&stmini_test_gpio[5])
#undef GPIOG
#define GPIOG (&stmini_test_gpio[6])
#undef GPIOH
#define GPIOH (&stmini_test_gpio[7])
#undef USART1
#define USART1 (&stmini_test_uart[0])
#undef LPUART1
#define LPUART1 (&stmini_test_uart[1])
#undef I2C1
#define I2C1 (&stmini_test_i2c[0])
#undef I2C2
#define I2C2 (&stmini_test_i2c[1])
#undef I2C3
#define I2C3 (&stmini_test_i2c[2])
#undef DMA1
#define DMA1 (&stmini_test_dma[0])
#undef DMA2
#define DMA2 (&stmini_test_dma[1])
#undef DMA1_Channel1
#define DMA1_Channel1 (&stmini_test_dma_channels[0])
#undef DMA1_Channel2
#define DMA1_Channel2 (&stmini_test_dma_channels[1])
#undef DMA1_Channel3
#define DMA1_Channel3 (&stmini_test_dma_channels[2])
#undef DMA1_Channel4
#define DMA1_Channel4 (&stmini_test_dma_channels[3])
#undef DMA1_Channel5
#define DMA1_Channel5 (&stmini_test_dma_channels[4])
#undef DMA1_Channel6
#define DMA1_Channel6 (&stmini_test_dma_channels[5])
#undef DMA1_Channel7
#define DMA1_Channel7 (&stmini_test_dma_channels[6])
#undef DMA1_Channel8
#define DMA1_Channel8 (&stmini_test_dma_channels[7])
#undef DMA2_Channel1
#define DMA2_Channel1 (&stmini_test_dma_channels[8])
#undef DMA2_Channel2
#define DMA2_Channel2 (&stmini_test_dma_channels[9])
#undef DMA2_Channel3
#define DMA2_Channel3 (&stmini_test_dma_channels[10])
#undef DMA2_Channel4
#define DMA2_Channel4 (&stmini_test_dma_channels[11])
#undef DMA2_Channel5
#define DMA2_Channel5 (&stmini_test_dma_channels[12])
#undef DMA2_Channel6
#define DMA2_Channel6 (&stmini_test_dma_channels[13])
#undef DMA2_Channel7
#define DMA2_Channel7 (&stmini_test_dma_channels[14])
#undef DMA2_Channel8
#define DMA2_Channel8 (&stmini_test_dma_channels[15])
#undef DMAMUX1_Channel0
#define DMAMUX1_Channel0 (&stmini_test_mux[0])
#undef DMAMUX1_Channel1
#define DMAMUX1_Channel1 (&stmini_test_mux[1])
#undef DMAMUX1_Channel2
#define DMAMUX1_Channel2 (&stmini_test_mux[2])
#undef DMAMUX1_Channel3
#define DMAMUX1_Channel3 (&stmini_test_mux[3])
#undef DMAMUX1_Channel4
#define DMAMUX1_Channel4 (&stmini_test_mux[4])
#undef DMAMUX1_Channel5
#define DMAMUX1_Channel5 (&stmini_test_mux[5])
#undef DMAMUX1_Channel6
#define DMAMUX1_Channel6 (&stmini_test_mux[6])
#undef DMAMUX1_Channel7
#define DMAMUX1_Channel7 (&stmini_test_mux[7])
#undef DMAMUX1_Channel8
#define DMAMUX1_Channel8 (&stmini_test_mux[8])
#undef DMAMUX1_Channel9
#define DMAMUX1_Channel9 (&stmini_test_mux[9])
#undef DMAMUX1_Channel10
#define DMAMUX1_Channel10 (&stmini_test_mux[10])
#undef DMAMUX1_Channel11
#define DMAMUX1_Channel11 (&stmini_test_mux[11])
#undef DMAMUX1_Channel12
#define DMAMUX1_Channel12 (&stmini_test_mux[12])
#undef DMAMUX1_Channel13
#define DMAMUX1_Channel13 (&stmini_test_mux[13])
#undef DMAMUX1_Channel14
#define DMAMUX1_Channel14 (&stmini_test_mux[14])
#undef DMAMUX1_Channel15
#define DMAMUX1_Channel15 (&stmini_test_mux[15])
#if defined(STMINI_DEVICE_STM32G473CC)
extern DAC_TypeDef stmini_test_dac;
extern COMP_TypeDef stmini_test_comp[2];
#undef DAC3
#define DAC3 (&stmini_test_dac)
#undef COMP1
#define COMP1 (&stmini_test_comp[0])
#undef COMP2
#define COMP2 (&stmini_test_comp[1])
#endif
#endif
