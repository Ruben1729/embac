#include "internal.h"

/* nRF54LM20A port masks (66 GPIO pins across P0..P3).
 * P0.00/P0.01 are reserved for the 32.768 kHz LFXO crystal when enabled. */
const embac_nrf_port_t embac_nrf_ports[4] = {
    [0] = {NRF_P0, 0x000000ffu, 0x00000000u},
    [1] = {NRF_P1, 0xffffffffu, 0x00000000u},
    [2] = {NRF_P2, 0x00000fffu, 0x00000000u},
    [3] = {NRF_P3, 0x0000ffffu, 0x00000000u},
};

const embac_pin_t embac_nrf_lfxo_pins[2] = {EMBAC_PIN_P0_00, EMBAC_PIN_P0_01};

const struct embac_clocks_descriptor embac_device_clocks = {.device = 1u};

/* Serial instance slots:
 *   slot 0: UARTE00 / SPIM00 (MCU domain, P2 pins)
 *   slot 1: UARTE20 / TWIM20 / TWIS20 / SPIM20 (Peripheral domain, P1/P3 pins)
 *   slot 2: UARTE21 / TWIM21 / TWIS21 / SPIM21 (Peripheral domain, P1/P3 pins)
 *   slot 3: UARTE22 / TWIM22 / TWIS22 / SPIM22 (Peripheral domain, P1/P3 pins)
 *   slot 4: UARTE30 / TWIM30 / TWIS30 / SPIM30 (Low-power domain, P0 pins)
 */
const struct embac_uart_descriptor embac_device_uarte00 = {
    .regs = NRF_UARTE00,
    .id = 0u,
    .slot = 0u,
    .irq = (uint16_t)SERIAL00_IRQn,
    .port_mask = (1u << 2u)};
const struct embac_uart_descriptor embac_device_uarte20 = {
    .regs = NRF_UARTE20,
    .id = 1u,
    .slot = 1u,
    .irq = (uint16_t)SERIAL20_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_uart_descriptor embac_device_uarte21 = {
    .regs = NRF_UARTE21,
    .id = 2u,
    .slot = 2u,
    .irq = (uint16_t)SERIAL21_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_uart_descriptor embac_device_uarte22 = {
    .regs = NRF_UARTE22,
    .id = 3u,
    .slot = 3u,
    .irq = (uint16_t)SERIAL22_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_uart_descriptor embac_device_uarte30 = {
    .regs = NRF_UARTE30,
    .id = 4u,
    .slot = 4u,
    .irq = (uint16_t)SERIAL30_IRQn,
    .port_mask = (1u << 0u)};

const struct embac_i2c_descriptor embac_device_twi20 = {
    .twim = NRF_TWIM20,
    .twis = NRF_TWIS20,
    .id = 0u,
    .slot = 1u,
    .irq = (uint16_t)SERIAL20_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_i2c_descriptor embac_device_twi21 = {
    .twim = NRF_TWIM21,
    .twis = NRF_TWIS21,
    .id = 1u,
    .slot = 2u,
    .irq = (uint16_t)SERIAL21_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_i2c_descriptor embac_device_twi22 = {
    .twim = NRF_TWIM22,
    .twis = NRF_TWIS22,
    .id = 2u,
    .slot = 3u,
    .irq = (uint16_t)SERIAL22_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_i2c_descriptor embac_device_twi30 = {
    .twim = NRF_TWIM30,
    .twis = NRF_TWIS30,
    .id = 3u,
    .slot = 4u,
    .irq = (uint16_t)SERIAL30_IRQn,
    .port_mask = (1u << 0u)};

const struct embac_spi_descriptor embac_device_spim00 = {
    .regs = NRF_SPIM00,
    .id = 0u,
    .slot = 0u,
    .irq = (uint16_t)SERIAL00_IRQn,
    .port_mask = (1u << 2u),
    .core_hz = 128000000u,
    .min_divisor = 4u};
const struct embac_spi_descriptor embac_device_spim20 = {
    .regs = NRF_SPIM20,
    .id = 1u,
    .slot = 1u,
    .irq = (uint16_t)SERIAL20_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u),
    .core_hz = 16000000u,
    .min_divisor = 2u};
const struct embac_spi_descriptor embac_device_spim21 = {
    .regs = NRF_SPIM21,
    .id = 2u,
    .slot = 2u,
    .irq = (uint16_t)SERIAL21_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u),
    .core_hz = 16000000u,
    .min_divisor = 2u};
const struct embac_spi_descriptor embac_device_spim22 = {
    .regs = NRF_SPIM22,
    .id = 3u,
    .slot = 3u,
    .irq = (uint16_t)SERIAL22_IRQn,
    .port_mask = (1u << 1u) | (1u << 3u),
    .core_hz = 16000000u,
    .min_divisor = 2u};
const struct embac_spi_descriptor embac_device_spim30 = {
    .regs = NRF_SPIM30,
    .id = 4u,
    .slot = 4u,
    .irq = (uint16_t)SERIAL30_IRQn,
    .port_mask = (1u << 0u),
    .core_hz = 16000000u,
    .min_divisor = 2u};

const struct embac_pwm_descriptor embac_device_pwm20 = {
    .regs = NRF_PWM20, .id = 0u, .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_pwm_descriptor embac_device_pwm21 = {
    .regs = NRF_PWM21, .id = 1u, .port_mask = (1u << 1u) | (1u << 3u)};
const struct embac_adc_descriptor embac_device_saadc = {.regs = NRF_SAADC,
                                                        .id = 0u};
const struct embac_wdt_descriptor embac_device_wdt30 = {.regs = NRF_WDT30,
                                                        .id = 0u};
const struct embac_flash_descriptor embac_device_rram = {
    .regs = NRF_RRAMC,
#ifdef EMBAC_HOST_TEST
    .base = 0u,
    .size = 16384u,
#else
    /* Top 16 KiB user storage partition in 2036 KiB RRAM. */
    .base = 0x001F8000u,
    .size = 16384u,
#endif
    .erase_block_size = 4096u,
    .write_granularity = 4u};

const embac_uart_instance_t embac_nrf_uarts[EMBAC_NRF_UART_COUNT] = {
    EMBAC_UARTE00, EMBAC_UARTE20, EMBAC_UARTE21, EMBAC_UARTE22, EMBAC_UARTE30};
const embac_i2c_instance_t embac_nrf_i2cs[EMBAC_NRF_I2C_COUNT] = {
    EMBAC_TWIM20, EMBAC_TWIM21, EMBAC_TWIM22, EMBAC_TWIM30};
const embac_spi_instance_t embac_nrf_spis[EMBAC_NRF_SPI_COUNT] = {
    EMBAC_SPIM00, EMBAC_SPIM20, EMBAC_SPIM21, EMBAC_SPIM22, EMBAC_SPIM30};
const embac_pwm_instance_t embac_nrf_pwms[EMBAC_NRF_PWM_COUNT] = {
    EMBAC_PWM20, EMBAC_PWM21};

const char* embac_device_name(void) { return "nrf54lm20a"; }

bool embac_device_dma_memory(const void* memory, size_t length) {
#ifdef EMBAC_HOST_TEST
	return memory != NULL && length != 0u && (uintptr_t)memory >= 4096u;
#else
	uintptr_t address = (uintptr_t)memory;
	if (length == 0u || address > UINTPTR_MAX - length)
		return false;
	/* nRF54LM20A Data RAM: 0x20000000..0x2007FD40 (523,584 bytes). */
	return address >= 0x20000000u && address + length <= 0x2007FD40u;
#endif
}
