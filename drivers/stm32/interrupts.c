#include "internal.h"
/* Strong optional handlers override startup weak aliases. The anchor forces
 * archive extraction. Disable STMINI_DEFAULT_IRQ_HANDLERS for custom vectors.
 */
void stmini_vectors_link(void) {}
#ifdef STMINI_DEFAULT_IRQ_HANDLERS
#define HANDLER(name) \
	void name##_IRQHandler(void) { stmini_dispatch_irq(name##_IRQn); }
HANDLER(USART1)
HANDLER(LPUART1)
HANDLER(I2C1_EV)
HANDLER(I2C1_ER)
HANDLER(I2C3_EV)
HANDLER(I2C3_ER)
#if defined(STMINI_DEVICE_STM32G473CC)
HANDLER(I2C2_EV)
HANDLER(I2C2_ER)
#endif
HANDLER(EXTI0)
HANDLER(EXTI1)
HANDLER(EXTI2)
HANDLER(EXTI3)
HANDLER(EXTI4)
HANDLER(EXTI9_5)
HANDLER(EXTI15_10)
HANDLER(DMA1_Channel1)
HANDLER(DMA1_Channel2)
HANDLER(DMA1_Channel3)
HANDLER(DMA1_Channel4)
HANDLER(DMA1_Channel5)
HANDLER(DMA1_Channel6)
HANDLER(DMA1_Channel7)
HANDLER(DMA2_Channel1)
HANDLER(DMA2_Channel2)
HANDLER(DMA2_Channel3)
HANDLER(DMA2_Channel4)
HANDLER(DMA2_Channel5)
HANDLER(DMA2_Channel6)
HANDLER(DMA2_Channel7)
#if defined(STMINI_DEVICE_STM32G473CC)
HANDLER(DMA1_Channel8)
HANDLER(DMA2_Channel8)
#endif

#endif
