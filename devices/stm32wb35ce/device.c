#include "internal.h"

/* Routes cross-checked against ST datasheets and stm32-data metadata. */
static const stmini_route_t usart1_routes[] = {
    {STMINI_PIN_PA10, ROUTE_RX, 7u, 0u},  {STMINI_PIN_PA11, ROUTE_CTS, 7u, 0u},
    {STMINI_PIN_PA12, ROUTE_RTS, 7u, 0u}, {STMINI_PIN_PA9, ROUTE_TX, 7u, 0u},
    {STMINI_PIN_PB3, ROUTE_RTS, 7u, 0u},  {STMINI_PIN_PB4, ROUTE_CTS, 7u, 0u},
    {STMINI_PIN_PB6, ROUTE_TX, 7u, 0u},   {STMINI_PIN_PB7, ROUTE_RX, 7u, 0u}};
static const stmini_route_t lpuart1_routes[] = {
    {STMINI_PIN_PA12, ROUTE_RX, 8u, 0u}, {STMINI_PIN_PA2, ROUTE_TX, 8u, 0u},
    {STMINI_PIN_PA3, ROUTE_RX, 8u, 0u},  {STMINI_PIN_PA6, ROUTE_CTS, 8u, 0u},
    {STMINI_PIN_PB1, ROUTE_RTS, 8u, 0u}, {STMINI_PIN_PB5, ROUTE_TX, 8u, 0u}};
static const stmini_route_t i2c1_routes[] = {
    {STMINI_PIN_PA10, ROUTE_SDA, 4u, 0u}, {STMINI_PIN_PA9, ROUTE_SCL, 4u, 0u},
    {STMINI_PIN_PB6, ROUTE_SCL, 4u, 0u},  {STMINI_PIN_PB7, ROUTE_SDA, 4u, 0u},
    {STMINI_PIN_PB8, ROUTE_SCL, 4u, 0u},  {STMINI_PIN_PB9, ROUTE_SDA, 4u, 0u}};
static const stmini_route_t i2c3_routes[] = {
    {STMINI_PIN_PA7, ROUTE_SCL, 4u, 0u}, {STMINI_PIN_PB4, ROUTE_SDA, 4u, 0u}};

const stmini_port_t stmini_ports[8] = {
    [0] = {GPIOA, 0xffffu, 0x6000u}, [1] = {GPIOB, 0x03ffu, 0x0000u},
    [2] = {GPIOC, 0xc000u, 0x0000u}, [4] = {GPIOE, 0x0010u, 0x0000u},
    [7] = {GPIOH, 0x0008u, 0x0008u},
};
const stmini_pin_t stmini_hse_pins[2] = {STMINI_PIN_NONE, STMINI_PIN_NONE};
const struct stmini_uart_descriptor stmini_device_usart1 = {
    .regs = USART1,
    .enable = &RCC->APB2ENR,
    .enable_mask = RCC_APB2ENR_USART1EN,
    .kernel_mask = RCC_CCIPR_USART1SEL,
    .routes = usart1_routes,
    .route_count = sizeof(usart1_routes) / sizeof(stmini_route_t),
    .id = 0u,
    .irq = USART1_IRQn,
    .bus = 2u,
    .tx_request = 15u,
    .rx_request = 14u,
    .low_power = false};
const struct stmini_uart_descriptor stmini_device_lpuart1 = {
    .regs = LPUART1,
    .enable = &RCC->APB1ENR2,
    .enable_mask = RCC_APB1ENR2_LPUART1EN,
    .kernel_mask = RCC_CCIPR_LPUART1SEL,
    .routes = lpuart1_routes,
    .route_count = sizeof(lpuart1_routes) / sizeof(stmini_route_t),
    .id = 1u,
    .irq = LPUART1_IRQn,
    .bus = 1u,
    .tx_request = 17u,
    .rx_request = 16u,
    .low_power = true};
const struct stmini_i2c_descriptor stmini_device_i2c1 = {
    .regs = I2C1,
    .enable = &RCC->APB1ENR1,
    .enable_mask = RCC_APB1ENR1_I2C1EN,
    .kernel_mask = RCC_CCIPR_I2C1SEL,
    .routes = i2c1_routes,
    .route_count = sizeof(i2c1_routes) / sizeof(stmini_route_t),
    .id = 0u,
    .event_irq = I2C1_EV_IRQn,
    .error_irq = I2C1_ER_IRQn};
const struct stmini_i2c_descriptor stmini_device_i2c2 = {.id = 1u};
const struct stmini_i2c_descriptor stmini_device_i2c3 = {
    .regs = I2C3,
    .enable = &RCC->APB1ENR1,
    .enable_mask = RCC_APB1ENR1_I2C3EN,
    .kernel_mask = RCC_CCIPR_I2C3SEL,
    .routes = i2c3_routes,
    .route_count = sizeof(i2c3_routes) / sizeof(stmini_route_t),
    .id = 2u,
    .event_irq = I2C3_EV_IRQn,
    .error_irq = I2C3_ER_IRQn};
const struct stmini_dma_descriptor stmini_device_dma1_ch1 = {
    .regs = DMA1_Channel1,
    .controller = DMA1,
    .mux = DMAMUX1_Channel0,
    .id = 0u,
    .irq = DMA1_Channel1_IRQn,
    .shift = 0u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch2 = {
    .regs = DMA1_Channel2,
    .controller = DMA1,
    .mux = DMAMUX1_Channel1,
    .id = 1u,
    .irq = DMA1_Channel2_IRQn,
    .shift = 4u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch3 = {
    .regs = DMA1_Channel3,
    .controller = DMA1,
    .mux = DMAMUX1_Channel2,
    .id = 2u,
    .irq = DMA1_Channel3_IRQn,
    .shift = 8u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch4 = {
    .regs = DMA1_Channel4,
    .controller = DMA1,
    .mux = DMAMUX1_Channel3,
    .id = 3u,
    .irq = DMA1_Channel4_IRQn,
    .shift = 12u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch5 = {
    .regs = DMA1_Channel5,
    .controller = DMA1,
    .mux = DMAMUX1_Channel4,
    .id = 4u,
    .irq = DMA1_Channel5_IRQn,
    .shift = 16u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch6 = {
    .regs = DMA1_Channel6,
    .controller = DMA1,
    .mux = DMAMUX1_Channel5,
    .id = 5u,
    .irq = DMA1_Channel6_IRQn,
    .shift = 20u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch7 = {
    .regs = DMA1_Channel7,
    .controller = DMA1,
    .mux = DMAMUX1_Channel6,
    .id = 6u,
    .irq = DMA1_Channel7_IRQn,
    .shift = 24u,
    .enable_mask = RCC_AHB1ENR_DMA1EN};
const struct stmini_dma_descriptor stmini_device_dma1_ch8 = {.id = 7u};
const struct stmini_dma_descriptor stmini_device_dma2_ch1 = {
    .regs = DMA2_Channel1,
    .controller = DMA2,
    .mux = DMAMUX1_Channel7,
    .id = 8u,
    .irq = DMA2_Channel1_IRQn,
    .shift = 0u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch2 = {
    .regs = DMA2_Channel2,
    .controller = DMA2,
    .mux = DMAMUX1_Channel8,
    .id = 9u,
    .irq = DMA2_Channel2_IRQn,
    .shift = 4u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch3 = {
    .regs = DMA2_Channel3,
    .controller = DMA2,
    .mux = DMAMUX1_Channel9,
    .id = 10u,
    .irq = DMA2_Channel3_IRQn,
    .shift = 8u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch4 = {
    .regs = DMA2_Channel4,
    .controller = DMA2,
    .mux = DMAMUX1_Channel10,
    .id = 11u,
    .irq = DMA2_Channel4_IRQn,
    .shift = 12u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch5 = {
    .regs = DMA2_Channel5,
    .controller = DMA2,
    .mux = DMAMUX1_Channel11,
    .id = 12u,
    .irq = DMA2_Channel5_IRQn,
    .shift = 16u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch6 = {
    .regs = DMA2_Channel6,
    .controller = DMA2,
    .mux = DMAMUX1_Channel12,
    .id = 13u,
    .irq = DMA2_Channel6_IRQn,
    .shift = 20u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch7 = {
    .regs = DMA2_Channel7,
    .controller = DMA2,
    .mux = DMAMUX1_Channel13,
    .id = 14u,
    .irq = DMA2_Channel7_IRQn,
    .shift = 24u,
    .enable_mask = RCC_AHB1ENR_DMA2EN};
const struct stmini_dma_descriptor stmini_device_dma2_ch8 = {.id = 15u};
const struct stmini_dac_descriptor stmini_device_dac3_ch1 = {
    .base = 0u, .id = 0u, .channel = 0u};
const struct stmini_comparator_descriptor stmini_device_comp1 = {
    .base = 0u, .id = 0u, .dac_channel = 0u};
const struct stmini_dac_descriptor stmini_device_dac3_ch2 = {
    .base = 0u, .id = 1u, .channel = 1u};
const struct stmini_comparator_descriptor stmini_device_comp2 = {
    .base = 0u, .id = 1u, .dac_channel = 1u};
const struct stmini_rcc_descriptor stmini_device_rcc = {.device = 2u};
const stmini_uart_instance_t stmini_uarts[2] = {STMINI_USART1, STMINI_LPUART1};
const stmini_i2c_instance_t stmini_i2cs[3] = {STMINI_I2C1, STMINI_I2C2,
                                              STMINI_I2C3};
const stmini_dma_channel_instance_t stmini_dmas[16] = {
    STMINI_DMA1_CH1, STMINI_DMA1_CH2, STMINI_DMA1_CH3, STMINI_DMA1_CH4,
    STMINI_DMA1_CH5, STMINI_DMA1_CH6, STMINI_DMA1_CH7, STMINI_DMA1_CH8,
    STMINI_DMA2_CH1, STMINI_DMA2_CH2, STMINI_DMA2_CH3, STMINI_DMA2_CH4,
    STMINI_DMA2_CH5, STMINI_DMA2_CH6, STMINI_DMA2_CH7, STMINI_DMA2_CH8};
const stmini_dac_channel_instance_t stmini_dacs[2] = {STMINI_DAC3_CH1,
                                                      STMINI_DAC3_CH2};
const stmini_comparator_instance_t stmini_comps[2] = {STMINI_COMP1,
                                                      STMINI_COMP2};
const char* stmini_device_name(void) { return "stm32wb35ce"; }
bool stmini_device_dma_memory(const void* memory, size_t length) {
#ifdef STMINI_HOST_TEST
	return memory != NULL && length != 0u && (uintptr_t)memory >= 4096u;
#else
	uintptr_t address = (uintptr_t)memory;
	if (length == 0u || address > UINTPTR_MAX - length)
		return false;
	return (address >= 0x20000000u && address + length <= 0x20008000u) ||
	       (address >= 0x20030000u && address + length <= 0x20040000u);
#endif
}
