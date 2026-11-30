#include <string.h>

#include "internal.h"
RCC_TypeDef stmini_test_rcc;
PWR_TypeDef stmini_test_pwr;
FLASH_TypeDef stmini_test_flash;
GPIO_TypeDef stmini_test_gpio[8];
USART_TypeDef stmini_test_uart[2];
I2C_TypeDef stmini_test_i2c[3];
DMA_TypeDef stmini_test_dma[2];
DMA_Channel_TypeDef stmini_test_dma_channels[16];
DMAMUX_Channel_TypeDef stmini_test_mux[16];
EXTI_TypeDef stmini_test_exti;
SYSCFG_TypeDef stmini_test_syscfg;
bool stmini_test_irq_enabled[128];
bool stmini_test_clocks_ready = true, stmini_test_uart_auto_tx = true;
void (*stmini_test_poll_hook)(void);
#if defined(STMINI_DEVICE_STM32G473CC)
DAC_TypeDef stmini_test_dac;
COMP_TypeDef stmini_test_comp[2];
#endif
void stmini_test_reset(void) {
	memset(&stmini_test_rcc, 0, sizeof(stmini_test_rcc));
	memset(&stmini_test_pwr, 0, sizeof(stmini_test_pwr));
	memset(&stmini_test_flash, 0, sizeof(stmini_test_flash));
	memset(stmini_test_gpio, 0, sizeof(stmini_test_gpio));
	memset(stmini_test_uart, 0, sizeof(stmini_test_uart));
	memset(stmini_test_i2c, 0, sizeof(stmini_test_i2c));
	memset(stmini_test_dma, 0, sizeof(stmini_test_dma));
	memset(stmini_test_dma_channels, 0, sizeof(stmini_test_dma_channels));
	memset(stmini_test_mux, 0, sizeof(stmini_test_mux));
	memset(&stmini_test_exti, 0, sizeof(stmini_test_exti));
	memset(&stmini_test_syscfg, 0, sizeof(stmini_test_syscfg));
	memset(stmini_test_irq_enabled, 0, sizeof(stmini_test_irq_enabled));
#if defined(STMINI_DEVICE_STM32G473CC)
	stmini_test_rcc.CR = RCC_CR_HSION | RCC_CR_HSIRDY;
	stmini_test_rcc.CFGR = 1u | (1u << RCC_CFGR_SWS_Pos);
	memset(&stmini_test_dac, 0, sizeof(stmini_test_dac));
	memset(stmini_test_comp, 0, sizeof(stmini_test_comp));
#endif
	stmini_test_clocks_ready = true;
	stmini_test_uart_auto_tx = true;
	stmini_test_poll_hook = NULL;
}
void stmini_test_poll(void) {
	if (stmini_test_clocks_ready) {
		if (RCC->CR & RCC_CR_HSION)
			RCC->CR |= RCC_CR_HSIRDY;
		if (RCC->CR & RCC_CR_HSEON)
			RCC->CR |= RCC_CR_HSERDY;
		if (RCC->CR & RCC_CR_PLLON)
			RCC->CR |= RCC_CR_PLLRDY;
		else
			RCC->CR &= ~RCC_CR_PLLRDY;
		if (RCC->BDCR & RCC_BDCR_LSEON)
			RCC->BDCR |= RCC_BDCR_LSERDY;
		RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SWS) |
		            ((RCC->CFGR & RCC_CFGR_SW) << RCC_CFGR_SWS_Pos);
	}
	for (unsigned i = 0; i < 2u; ++i) {
		USART_TypeDef* uart = &stmini_test_uart[i];
		if ((uart->CR1 & (USART_CR1_UE | USART_CR1_TE)) ==
		    (USART_CR1_UE | USART_CR1_TE))
			uart->ISR |= USART_ISR_TEACK;
		else
			uart->ISR &= ~USART_ISR_TEACK;
		if ((uart->CR1 & (USART_CR1_UE | USART_CR1_RE)) ==
		    (USART_CR1_UE | USART_CR1_RE))
			uart->ISR |= USART_ISR_REACK;
		else
			uart->ISR &= ~USART_ISR_REACK;
		if (stmini_test_uart_auto_tx && (uart->ISR & USART_ISR_TEACK))
			uart->ISR |= USART_ISR_TXE | USART_ISR_TC;
	}
#if defined(STMINI_DEVICE_STM32G473CC)
	if (DAC3->CR & DAC_CR_EN1)
		DAC3->SR |= DAC_SR_DAC1RDY;
	else
		DAC3->SR &= ~DAC_SR_DAC1RDY;
	if (DAC3->CR & DAC_CR_EN2)
		DAC3->SR |= DAC_SR_DAC2RDY;
	else
		DAC3->SR &= ~DAC_SR_DAC2RDY;
#endif
	if (stmini_test_poll_hook)
		stmini_test_poll_hook();
}
