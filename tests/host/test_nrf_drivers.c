#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/comparator.h>
#include <embac/hal/dac.h>
#include <embac/hal/dma.h>
#include <embac/hal/exti.h>
#include <embac/hal/gpio.h>
#include <embac/hal/i2c.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

static uint32_t ticks;
static uint32_t now_ms(void* user) {
	(void)user;
	return ticks++;
}

static void clock_ready_poll(void) {
	if (NRF_CLOCK->TASKS_XOSTART)
		NRF_CLOCK->EVENTS_XOSTARTED = 1u;
	if (NRF_CLOCK->TASKS_LFCLKSTART)
		NRF_CLOCK->EVENTS_LFCLKSTARTED = 1u;
}

static void uarte20_tx_complete_poll(void) {
	if (NRF_UARTE20->TASKS_DMA.TX.START) {
		EMBAC_FAKE_REG_WRITE(NRF_UARTE20->DMA.TX.AMOUNT,
		                     NRF_UARTE20->DMA.TX.MAXCNT);
		NRF_UARTE20->EVENTS_DMA.TX.END = 1u;
	}
	if (NRF_UARTE20->TASKS_DMA.RX.START) {
		EMBAC_FAKE_REG_WRITE(NRF_UARTE20->DMA.RX.AMOUNT,
		                     NRF_UARTE20->DMA.RX.MAXCNT);
		NRF_UARTE20->EVENTS_DMA.RX.END = 1u;
	}
}

static void twi21_complete_poll(void) {
	if (NRF_TWIM21->TASKS_DMA.TX.START) {
		EMBAC_FAKE_REG_WRITE(NRF_TWIM21->DMA.TX.AMOUNT,
		                     NRF_TWIM21->DMA.TX.MAXCNT);
		NRF_TWIM21->EVENTS_STOPPED = 1u;
	}
	if (NRF_TWIM21->TASKS_DMA.RX.START) {
		EMBAC_FAKE_REG_WRITE(NRF_TWIM21->DMA.RX.AMOUNT,
		                     NRF_TWIM21->DMA.RX.MAXCNT);
		NRF_TWIM21->EVENTS_STOPPED = 1u;
	}
}

static void twi21_nack_poll(void) {
	if (NRF_TWIM21->TASKS_DMA.TX.START) {
		NRF_TWIM21->ERRORSRC = TWIM_ERRORSRC_ANACK_Msk;
		NRF_TWIM21->EVENTS_ERROR = 1u;
	}
}

static unsigned async_tx_calls, async_rx_calls;
static embac_status_t last_tx_status, last_rx_status;
static size_t last_tx_len, last_rx_len;

static void on_tx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	++async_tx_calls;
	last_tx_status = status;
	last_tx_len = transferred;
}

static void on_rx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	++async_rx_calls;
	last_rx_status = status;
	last_rx_len = transferred;
}

int main(void) {
	embac_nrf_test_reset();
	assert(strcmp(embac_device_name(), "nrf54lm20a") == 0);
	assert(embac_device_pin_available(EMBAC_PIN_P0_00));
	assert(embac_device_pin_available(EMBAC_PIN_P1_31));
	assert(embac_device_pin_available(EMBAC_PIN_P2_11));
	assert(embac_device_pin_available(EMBAC_PIN_P3_15));
	assert(!embac_device_pin_available(EMBAC_PIN(0u, 8u)));
	assert(!embac_device_pin_available(EMBAC_PIN(4u, 0u)));

	assert(embac_time_set_source(now_ms, NULL) == EMBAC_OK);

	/* Clocks: 128 MHz PLL + 32 MHz HFXO + 32.768 kHz LFXO + timeout rollback */
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_clocks_with_system_source(&ccfg, EMBAC_CLOCK_SOURCE_PLL);
	embac_clocks_with_hf_crystal_hz(&ccfg, 32000000u);
	embac_clocks_with_lf_crystal_hz(&ccfg, 32768u);
	embac_clocks_with_startup_timeout_ms(&ccfg, 5u);
	/* Without poll hook, HFXO times out and rolls back cleanly */
	assert(embac_clocks_build(&ccfg, &clocks) == EMBAC_ERROR_TIMEOUT);
	assert(embac_clocks_system_hz(&clocks) == 0u);

	embac_nrf_test_poll_hook = clock_ready_poll;
	assert(embac_clocks_build(&ccfg, &clocks) == EMBAC_OK);
	assert(embac_clocks_system_hz(&clocks) == 128000000u);
	assert(NRF_OSCILLATORS->PLL.FREQ ==
	       (OSCILLATORS_PLL_FREQ_FREQ_CK128M << OSCILLATORS_PLL_FREQ_FREQ_Pos));
	/* LFXO pins P0.00/P0.01 are reserved while clocks own them */
	embac_gpio_output_t bad_lfxo_pin = {0};
	embac_gpio_output_config_t lfxo_gcfg =
	    embac_gpio_output_config(EMBAC_PIN_P0_00);
	assert(embac_gpio_output_build(&lfxo_gcfg, &bad_lfxo_pin) ==
	       EMBAC_ERROR_RESOURCE_BUSY);

	/* GPIO input, output, open-drain & exclusive pin ownership */
	embac_gpio_output_t led = {0};
	embac_gpio_output_config_t ocfg = embac_gpio_output_config(EMBAC_PIN_P1_20);
	embac_gpio_output_with_initial_level(&ocfg, EMBAC_GPIO_HIGH);
	embac_gpio_output_with_speed(&ocfg, EMBAC_GPIO_SPEED_HIGH);
	assert(embac_gpio_output_build(&ocfg, &led) == EMBAC_OK);
	assert((NRF_P1->OUT & (1u << 20u)) != 0u);
	assert(embac_gpio_output_write(&led, EMBAC_GPIO_LOW) == EMBAC_OK);
	assert((NRF_P1->OUT & (1u << 20u)) == 0u);

	embac_gpio_input_t dup = {0};
	embac_gpio_input_config_t icfg = embac_gpio_input_config(EMBAC_PIN_P1_20);
	assert(embac_gpio_input_build(&icfg, &dup) == EMBAC_ERROR_RESOURCE_BUSY);

	embac_gpio_open_drain_t od = {0};
	embac_gpio_open_drain_config_t odcfg =
	    embac_gpio_open_drain_config(EMBAC_PIN_P3_05);
	embac_gpio_open_drain_with_pull(&odcfg, EMBAC_GPIO_PULL_UP);
	assert(embac_gpio_open_drain_build(&odcfg, &od) == EMBAC_OK);
	assert((NRF_P3->PIN_CNF[5] & GPIO_PIN_CNF_DRIVE1_Msk) ==
	       (GPIO_PIN_CNF_DRIVE1_D1 << GPIO_PIN_CNF_DRIVE1_Pos));
	assert(embac_gpio_open_drain_drive_low(&od) == EMBAC_OK);
	assert(embac_gpio_open_drain_release(&od) == EMBAC_OK);

	/* GPIOTE EXTI input (GPIOTE20 only supports P1 and P3, not P2) */
	embac_exti_input_t btn = {0};
	embac_exti_input_config_t bad_ecfg = embac_exti_input_config(EMBAC_PIN_P2_00);
	assert(embac_exti_input_build(&bad_ecfg, &btn) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	embac_exti_input_config_t ecfg = embac_exti_input_config(EMBAC_PIN_P1_08);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_UP);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_BOTH_EDGES);
	assert(embac_exti_input_build(&ecfg, &btn) == EMBAC_OK);
	assert(embac_nrf_test_irq_enabled[EMBAC_NRF_GPIOTE20_IRQn]);
	NRF_GPIOTE20->EVENTS_IN[btn._channel] = 1u;
	embac_device_on_irq((uint32_t)EMBAC_NRF_GPIOTE20_IRQn);
	assert(btn._events == 1u);
	EMBAC_FAKE_REG_WRITE(NRF_P1->IN, NRF_P1->IN | (1u << 8u));
	assert(embac_exti_input_wait_for_level(&btn, EMBAC_GPIO_HIGH, 5u) ==
	       EMBAC_OK);
	assert(embac_exti_input_deinit(&btn) == EMBAC_OK);
	assert(!embac_nrf_test_irq_enabled[EMBAC_NRF_GPIOTE20_IRQn]);

	/* UARTE20 blocking + domain pin check + shared-slot conflict with TWIM20 */
	embac_uart_t uart = {0};
	embac_uart_config_t ucfg = embac_uart_config(EMBAC_UARTE20);
	embac_uart_with_clocks(&ucfg, &clocks);
	/* Wrong power-domain pin (P0 is low-power domain, UARTE20 is P1/P3) */
	embac_uart_with_tx_pin(&ucfg, EMBAC_PIN_P0_02);
	assert(embac_uart_build(&ucfg, &uart) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);
	embac_uart_with_tx_pin(&ucfg, EMBAC_PIN_P1_04);
	embac_uart_with_rx_pin(&ucfg, EMBAC_PIN_P1_05);
	embac_uart_with_baudrate(&ucfg, 115200u);
	embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_BLOCKING);
	assert(embac_uart_build(&ucfg, &uart) == EMBAC_OK);

	/* Shared slot 1 conflict: TWIM20 and SPIM20 cannot be built while UARTE20 is live */
	embac_i2c_controller_t conflict_i2c = {0};
	embac_i2c_controller_config_t c_i2c =
	    embac_i2c_controller_config(EMBAC_TWIM20);
	embac_i2c_controller_with_clocks(&c_i2c, &clocks);
	embac_i2c_controller_with_scl_pin(&c_i2c, EMBAC_PIN_P1_10);
	embac_i2c_controller_with_sda_pin(&c_i2c, EMBAC_PIN_P1_11);
	assert(embac_i2c_controller_build(&c_i2c, &conflict_i2c) ==
	       EMBAC_ERROR_RESOURCE_BUSY);

	embac_spi_controller_t conflict_spi = {0};
	embac_spi_controller_config_t c_spi =
	    embac_spi_controller_config(EMBAC_SPIM20);
	embac_spi_controller_with_clocks(&c_spi, &clocks);
	embac_spi_controller_with_sck_pin(&c_spi, EMBAC_PIN_P1_10);
	embac_spi_controller_with_mosi_pin(&c_spi, EMBAC_PIN_P1_11);
	assert(embac_spi_controller_build(&c_spi, &conflict_spi) ==
	       EMBAC_ERROR_RESOURCE_BUSY);

	/* Clocks cannot be dismantled while peripherals borrow them */
	assert(embac_clocks_deinit(&clocks) == EMBAC_ERROR_RESOURCE_BUSY);

	/* EasyDMA rejects non-RAM / low-address buffers */
	size_t written = 0u, received = 0u;
	assert(embac_uart_write_blocking(&uart, (const uint8_t*)0x100u, 4u,
	                                 &written, 10u) ==
	       EMBAC_ERROR_INVALID_CONFIGURATION);

	uint8_t tx_buf[4] = {'e', 'm', 'b', 'a'};
	uint8_t rx_buf[4] = {0};
	embac_nrf_test_poll_hook = uarte20_tx_complete_poll;
	assert(embac_uart_write_blocking(&uart, tx_buf, sizeof(tx_buf), &written,
	                                 10u) == EMBAC_OK);
	assert(written == 4u);
	assert(embac_uart_read_blocking(&uart, rx_buf, sizeof(rx_buf), &received,
	                                10u) == EMBAC_OK);
	assert(received == 4u);
	assert(embac_uart_deinit(&uart) == EMBAC_OK);

	/* UARTE20 async IRQ mode + RX overrun error + abort */
	embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_INTERRUPT);
	assert(embac_uart_build(&ucfg, &uart) == EMBAC_OK);
	assert(embac_uart_write_async(&uart, tx_buf, 4u, on_tx, NULL) == EMBAC_OK);
	assert(embac_uart_read_async(&uart, rx_buf, 4u, on_rx, NULL) == EMBAC_OK);
	EMBAC_FAKE_REG_WRITE(NRF_UARTE20->DMA.TX.AMOUNT, 4u);
	NRF_UARTE20->EVENTS_DMA.TX.END = 1u;
	embac_device_on_irq((uint32_t)SERIAL20_IRQn);
	assert(async_tx_calls == 1u && last_tx_status == EMBAC_OK &&
	       last_tx_len == 4u);
	NRF_UARTE20->ERRORSRC = UARTE_ERRORSRC_OVERRUN_Msk;
	NRF_UARTE20->EVENTS_ERROR = 1u;
	embac_device_on_irq((uint32_t)SERIAL20_IRQn);
	assert(async_rx_calls == 1u && last_rx_status == EMBAC_ERROR_OVERFLOW);
	assert(embac_uart_read_async(&uart, rx_buf, 4u, on_rx, NULL) == EMBAC_OK);
	assert(embac_uart_abort(&uart, 10u) == EMBAC_OK);
	assert(async_rx_calls == 2u && last_rx_status == EMBAC_ERROR_CANCELLED);
	assert(embac_uart_deinit(&uart) == EMBAC_OK);

	/* TWIM21 controller write/read/NACK */
	embac_i2c_controller_t i2c = {0};
	embac_i2c_controller_config_t twi_cfg =
	    embac_i2c_controller_config(EMBAC_TWIM21);
	embac_i2c_controller_with_clocks(&twi_cfg, &clocks);
	embac_i2c_controller_with_scl_pin(&twi_cfg, EMBAC_PIN_P1_10);
	embac_i2c_controller_with_sda_pin(&twi_cfg, EMBAC_PIN_P1_11);
	embac_i2c_controller_with_bus_frequency_hz(&twi_cfg, 400000u);
	assert(embac_i2c_controller_build(&twi_cfg, &i2c) == EMBAC_OK);
	embac_nrf_test_poll_hook = twi21_complete_poll;
	size_t xfer = 0u;
	assert(embac_i2c_controller_write(&i2c, 0x48u, tx_buf, 2u, &xfer, 10u) ==
	       EMBAC_OK);
	assert(xfer == 2u);
	embac_nrf_test_poll_hook = twi21_nack_poll;
	assert(embac_i2c_controller_write(&i2c, 0x48u, tx_buf, 2u, &xfer, 10u) ==
	       EMBAC_ERROR_NACK);
	assert(embac_i2c_controller_deinit(&i2c) == EMBAC_OK);

	/* TWIS22 target mailbox */
	embac_i2c_target_t target = {0};
	embac_i2c_target_config_t tcfg = embac_i2c_target_config(EMBAC_TWIM22);
	embac_i2c_target_with_clocks(&tcfg, &clocks);
	embac_i2c_target_with_scl_pin(&tcfg, EMBAC_PIN_P1_12);
	embac_i2c_target_with_sda_pin(&tcfg, EMBAC_PIN_P1_13);
	embac_i2c_target_with_address_7bit(&tcfg, 0x2Au);
	assert(embac_i2c_target_build(&tcfg, &target) == EMBAC_OK);
	assert(embac_i2c_target_listen(&target, rx_buf, sizeof(rx_buf), 3u) ==
	       EMBAC_OK);
	NRF_TWIS22->EVENTS_WRITE = 1u;
	embac_device_on_irq((uint32_t)SERIAL22_IRQn);
	EMBAC_FAKE_REG_WRITE(NRF_TWIS22->DMA.RX.AMOUNT, 3u);
	NRF_TWIS22->EVENTS_STOPPED = 1u;
	embac_device_on_irq((uint32_t)SERIAL22_IRQn);
	size_t req_len = 0u;
	embac_status_t req_status = EMBAC_ERROR_IO;
	assert(embac_i2c_target_request(&target, &req_len, &req_status) ==
	       EMBAC_OK);
	assert(req_len == 3u && req_status == EMBAC_OK);
	assert(embac_i2c_target_respond(&target, tx_buf, 2u) == EMBAC_OK);
	assert(embac_i2c_target_deinit(&target) == EMBAC_OK);

	/* Unsupported STM32-specific peripherals fail cleanly */
	embac_dma_channel_t dma = {0};
	assert(embac_dma_channel_build(NULL, &dma) == EMBAC_ERROR_UNSUPPORTED);
	embac_dac_channel_t dac = {0};
	assert(embac_dac_channel_build(NULL, &dac) == EMBAC_ERROR_UNSUPPORTED);
	embac_comparator_t comp = {0};
	assert(embac_comparator_build(NULL, &comp) == EMBAC_ERROR_UNSUPPORTED);

	assert(embac_gpio_output_deinit(&led) == EMBAC_OK);
	assert(embac_gpio_open_drain_deinit(&od) == EMBAC_OK);
	assert(embac_clocks_deinit(&clocks) == EMBAC_OK);

	puts("nRF54LM20A register tests passed");
	return 0;
}
