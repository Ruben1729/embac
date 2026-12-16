/* Deep wired 6-jumper PCA10184 HIL stress suite (Tests 12..18):
 *   Test 12: UARTE21 blocking timeout, 1 Mbps EasyDMA+EvenParity+2Stop, mid-flight abort+recovery
 *   Test 13: TWIM21 <-> TWIS22 400 kHz EasyDMA bursts, target RX overflow IRQ+canary, real NACK
 *   Test 14: SPIM21 Modes 0..3, 8 MHz 128B EasyDMA+canaries, LSB_FIRST, TX-only & RX-only DMA
 *   Test 15: GPIO -> GPIOTE20 exact Rising-only, Falling-only, Both-edges IRQs + wait timeout
 *   Test 16: PWM20 EasyDMA 1 kHz vs 4 kHz frequency scaling + 0% duty quiescence via GPIOTE20
 *   Test 17: GPIO -> SAADC AIN4 EasyDMA across all 4 hardware resolutions (8/10/12/14-bit scaling)
 *   Test 18: Concurrent 5-engine EasyDMA + 4-IRQ nested NVIC preemption storm + embac_loop/timer
 */
#include <embac/device.h>
#include <embac/hal/adc.h>
#include <embac/hal/clocks.h>
#include <embac/hal/exti.h>
#include <embac/hal/gpio.h>
#include <embac/hal/i2c.h>
#include <embac/hal/pwm.h>
#include <embac/hal/spi.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <embac/runtime/loop.h>
#include <embac/runtime/timer.h>
#include <embac_nrf54_grtc.h>
#include <nrf.h>

#include "../boards/nrf54lm20_dk.h"
#include "../common/hil_runner.h"

static volatile bool lb_tx_done, lb_rx_done;
static volatile embac_status_t lb_tx_status, lb_rx_status;
static volatile size_t lb_tx_len, lb_rx_len;

static void on_lb_tx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	lb_tx_status = status;
	lb_tx_len = transferred;
	lb_tx_done = true;
}

static void on_lb_rx(void* user, embac_status_t status, size_t transferred) {
	(void)user;
	lb_rx_status = status;
	lb_rx_len = transferred;
	lb_rx_done = true;
}

static bool bytes_eq(const uint8_t* a, const uint8_t* b, size_t n) {
	for (size_t i = 0u; i < n; ++i)
		if (a[i] != b[i])
			return false;
	return true;
}

static void fill_pattern(uint8_t* dst, size_t n, uint8_t seed) {
	for (size_t i = 0u; i < n; ++i)
		dst[i] = (uint8_t)((seed + (uint8_t)(i * 37u)) ^ 0x5Au);
}

static void test_lb_uart(const embac_clocks_t* clocks) {
	uint32_t fail = 120u;
	bool ok = true;

	/* 1. Blocking mode: TX completion + RX timeout with 0 incoming bytes */
	{
		embac_uart_t uart = {0};
		embac_uart_config_t bcfg = embac_uart_config(HIL_LB_UART);
		embac_uart_with_clocks(&bcfg, clocks);
		embac_uart_with_tx_pin(&bcfg, HIL_LB_UART_TX);
		embac_uart_with_rx_pin(&bcfg, HIL_LB_UART_RX);
		embac_uart_with_baudrate(&bcfg, 115200u);
		embac_uart_with_mode(&bcfg, EMBAC_UART_MODE_BLOCKING);
		uint8_t tx[16], rx[8] = {0};
		fill_pattern(tx, sizeof(tx), 0x11u);
		size_t written = 0u, received = 99u;
		ok = embac_uart_build(&bcfg, &uart) == EMBAC_OK &&
		     embac_uart_write_blocking(&uart, tx, sizeof(tx), &written, 50u) ==
		         EMBAC_OK &&
		     written == sizeof(tx) &&
		     embac_uart_read_blocking(&uart, rx, sizeof(rx), &received, 5u) ==
		         EMBAC_ERROR_TIMEOUT &&
		     received == 0u && embac_uart_deinit(&uart) == EMBAC_OK;
		if (!ok)
			fail = 121u;
	}

	/* 2. Interrupt mode: mid-flight abort during active 256B transfer + clean recovery */
	if (ok) {
		embac_uart_t uart = {0};
		embac_uart_config_t icfg = embac_uart_config(HIL_LB_UART);
		embac_uart_with_clocks(&icfg, clocks);
		embac_uart_with_tx_pin(&icfg, HIL_LB_UART_TX);
		embac_uart_with_rx_pin(&icfg, HIL_LB_UART_RX);
		embac_uart_with_baudrate(&icfg, 115200u);
		embac_uart_with_mode(&icfg, EMBAC_UART_MODE_INTERRUPT);
		embac_uart_with_interrupt_priority(&icfg, 3u);

		uint8_t big_tx[256], big_rx[256];
		fill_pattern(big_tx, sizeof(big_tx), 0x22u);
		fill_pattern(big_rx, sizeof(big_rx), 0x00u);
		lb_tx_done = false;
		lb_rx_done = false;
		ok = embac_uart_build(&icfg, &uart) == EMBAC_OK &&
		     embac_uart_read_async(&uart, big_rx, sizeof(big_rx), on_lb_rx,
		                           NULL) == EMBAC_OK &&
		     embac_uart_write_async(&uart, big_tx, sizeof(big_tx), on_lb_tx,
		                            NULL) == EMBAC_OK;
		/* ~3 ms at 115200 shifts ~34 of 256 bytes: guaranteed mid-flight! */
		embac_nrf_grtc_sleep_us(3000u);
		ok = ok && embac_uart_abort(&uart, 20u) == EMBAC_OK && lb_tx_done &&
		     lb_rx_done && lb_tx_status == EMBAC_ERROR_CANCELLED &&
		     lb_rx_status == EMBAC_ERROR_CANCELLED && lb_tx_len > 0u &&
		     lb_tx_len < sizeof(big_tx);
		if (!ok)
			fail = 122u;

		/* Immediate post-abort recovery transfer on the same UART instance */
		if (ok) {
			embac_nrf_grtc_sleep_us(500u);
			uint8_t rec_tx[32], rec_rx[32] = {0};
			fill_pattern(rec_tx, sizeof(rec_tx), 0x77u);
			lb_tx_done = false;
			lb_rx_done = false;
			ok = embac_uart_read_async(&uart, rec_rx, sizeof(rec_rx), on_lb_rx,
			                           NULL) == EMBAC_OK &&
			     embac_uart_write_async(&uart, rec_tx, sizeof(rec_tx), on_lb_tx,
			                            NULL) == EMBAC_OK;
			uint32_t start = embac_time_now_ms();
			while (ok && (!lb_tx_done || !lb_rx_done) &&
			       (uint32_t)(embac_time_now_ms() - start) < 50u) {
			}
			ok = ok && lb_tx_done && lb_rx_done && lb_tx_status == EMBAC_OK &&
			     lb_rx_status == EMBAC_OK && lb_rx_len == sizeof(rec_rx) &&
			     bytes_eq(rec_tx, rec_rx, sizeof(rec_tx));
			if (!ok)
				fail = 123u;
		}
		if (embac_uart_deinit(&uart) != EMBAC_OK)
			ok = false;
	}

	/* 3. DMA mode at 1 Mbps with Even Parity + 2 Stop Bits + 256B payload + canaries */
	if (ok) {
		embac_uart_t uart = {0};
		embac_uart_config_t dcfg = embac_uart_config(HIL_LB_UART);
		embac_uart_with_clocks(&dcfg, clocks);
		embac_uart_with_tx_pin(&dcfg, HIL_LB_UART_TX);
		embac_uart_with_rx_pin(&dcfg, HIL_LB_UART_RX);
		embac_uart_with_baudrate(&dcfg, 1000000u);
		embac_uart_with_parity(&dcfg, EMBAC_UART_PARITY_EVEN);
		embac_uart_with_stop_bits(&dcfg, EMBAC_UART_STOP_BITS_2);
		embac_uart_with_mode(&dcfg, EMBAC_UART_MODE_DMA);
		embac_uart_with_interrupt_priority(&dcfg, 2u);

		uint8_t fast_tx[256], framed_rx[260];
		fill_pattern(fast_tx, sizeof(fast_tx), 0x99u);
		for (size_t i = 0u; i < sizeof(framed_rx); ++i)
			framed_rx[i] = 0xEEu;
		lb_tx_done = false;
		lb_rx_done = false;
		ok = embac_uart_build(&dcfg, &uart) == EMBAC_OK &&
		     embac_uart_read_async(&uart, &framed_rx[2], 256u, on_lb_rx,
		                           NULL) == EMBAC_OK &&
		     embac_uart_write_async(&uart, fast_tx, sizeof(fast_tx), on_lb_tx,
		                            NULL) == EMBAC_OK;
		uint32_t start = embac_time_now_ms();
		while (ok && (!lb_tx_done || !lb_rx_done) &&
		       (uint32_t)(embac_time_now_ms() - start) < 50u) {
		}
		ok = ok && lb_tx_done && lb_rx_done && lb_tx_status == EMBAC_OK &&
		     lb_rx_status == EMBAC_OK && lb_tx_len == 256u &&
		     lb_rx_len == 256u && bytes_eq(fast_tx, &framed_rx[2], 256u) &&
		     framed_rx[0] == 0xEEu && framed_rx[1] == 0xEEu &&
		     framed_rx[258] == 0xEEu && framed_rx[259] == 0xEEu;
		if (!ok)
			fail = 124u;
		if (embac_uart_deinit(&uart) != EMBAC_OK)
			ok = false;
	}

	embac_hil_record(12u, ok, ok ? 0u : fail);
}

static void test_lb_i2c(const embac_clocks_t* clocks) {
	embac_i2c_controller_t ctrl = {0};
	embac_i2c_controller_config_t ccfg =
	    embac_i2c_controller_config(HIL_LB_I2C_CTRL);
	embac_i2c_controller_with_clocks(&ccfg, clocks);
	embac_i2c_controller_with_scl_pin(&ccfg, HIL_LB_I2C_CTRL_SCL);
	embac_i2c_controller_with_sda_pin(&ccfg, HIL_LB_I2C_CTRL_SDA);
	embac_i2c_controller_with_bus_frequency_hz(&ccfg, 400000u);
	embac_i2c_controller_with_internal_pullups(&ccfg, true);

	embac_i2c_target_t tgt = {0};
	embac_i2c_target_config_t tcfg = embac_i2c_target_config(HIL_LB_I2C_TGT);
	embac_i2c_target_with_clocks(&tcfg, clocks);
	embac_i2c_target_with_scl_pin(&tcfg, HIL_LB_I2C_TGT_SCL);
	embac_i2c_target_with_sda_pin(&tcfg, HIL_LB_I2C_TGT_SDA);
	embac_i2c_target_with_address_7bit(&tcfg, 0x2Au);
	embac_i2c_target_with_internal_pullups(&tcfg, true);

	uint32_t fail = 130u;
	bool ctrl_ok = embac_i2c_controller_build(&ccfg, &ctrl) == EMBAC_OK;
	bool tgt_ok = embac_i2c_target_build(&tcfg, &tgt) == EMBAC_OK;
	bool ok = ctrl_ok && tgt_ok;
	if (ok) {
		uint8_t tgt_arena[36];
		for (size_t i = 0u; i < sizeof(tgt_arena); ++i)
			tgt_arena[i] = 0xA5u;
		/* Listen with capacity = 32 bytes surrounded by 2-byte guard canaries */
		embac_nrf_grtc_sleep_us(200u);
		ok = embac_i2c_target_listen(&tgt, &tgt_arena[2], 32u, 3u) == EMBAC_OK;

		/* Two consecutive 32-byte 400 kHz Fast-Mode write + read DMA bursts */
		for (unsigned round = 0u; round < 2u && ok; ++round) {
			uint8_t ctrl_tx[32], tgt_tx[32], ctrl_rx[32] = {0};
			fill_pattern(ctrl_tx, sizeof(ctrl_tx), (uint8_t)(0x30u + round));
			fill_pattern(tgt_tx, sizeof(tgt_tx), (uint8_t)(0x80u + round));
			size_t xfer = 0u, req_len = 0u;
			embac_status_t req_st = EMBAC_ERROR_IO;

			ok = embac_i2c_controller_write(&ctrl, 0x2Au, ctrl_tx,
			                                sizeof(ctrl_tx), &xfer,
			                                50u) == EMBAC_OK &&
			     xfer == sizeof(ctrl_tx);
			if (!ok) {
				fail = 131u;
				break;
			}
			uint32_t start = embac_time_now_ms();
			embac_status_t st = EMBAC_ERROR_RESOURCE_BUSY;
			while (st == EMBAC_ERROR_RESOURCE_BUSY &&
			       (uint32_t)(embac_time_now_ms() - start) < 50u)
				st = embac_i2c_target_request(&tgt, &req_len, &req_st);
			ok = st == EMBAC_OK && req_st == EMBAC_OK && req_len == 32u &&
			     bytes_eq(&tgt_arena[2], ctrl_tx, 32u) &&
			     tgt_arena[0] == 0xA5u && tgt_arena[1] == 0xA5u &&
			     tgt_arena[34] == 0xA5u && tgt_arena[35] == 0xA5u;
			if (!ok) {
				fail = 132u;
				break;
			}
			ok = embac_i2c_target_respond(&tgt, tgt_tx, sizeof(tgt_tx)) ==
			         EMBAC_OK &&
			     embac_i2c_controller_read(&ctrl, 0x2Au, ctrl_rx,
			                               sizeof(ctrl_rx), &xfer,
			                               50u) == EMBAC_OK &&
			     xfer == 32u && bytes_eq(ctrl_rx, tgt_tx, 32u);
			if (!ok)
				fail = 133u;
		}

		/* Intentional target RX overflow (36B write into 32B TWIS EasyDMA buffer) */
		if (ok) {
			uint8_t over_tx[36];
			fill_pattern(over_tx, sizeof(over_tx), 0xCCu);
			size_t xfer = 0u, req_len = 0u;
			embac_status_t req_st = EMBAC_OK;
			(void)embac_i2c_controller_write(&ctrl, 0x2Au, over_tx,
			                                 sizeof(over_tx), &xfer, 50u);
			uint32_t start = embac_time_now_ms();
			embac_status_t st = EMBAC_ERROR_RESOURCE_BUSY;
			while (st == EMBAC_ERROR_RESOURCE_BUSY &&
			       (uint32_t)(embac_time_now_ms() - start) < 50u)
				st = embac_i2c_target_request(&tgt, &req_len, &req_st);
			ok = st == EMBAC_OK && req_st == EMBAC_ERROR_OVERFLOW &&
			     tgt_arena[0] == 0xA5u && tgt_arena[1] == 0xA5u &&
			     tgt_arena[34] == 0xA5u && tgt_arena[35] == 0xA5u;
			if (!ok)
				fail = 134u;
		}

		/* Unaddressed target must return real hardware NACK */
		if (ok) {
			uint8_t b = 0x55u;
			size_t xfer = 0u;
			ok = embac_i2c_controller_write(&ctrl, 0x55u, &b, 1u, &xfer, 50u) ==
			     EMBAC_ERROR_NACK;
			if (!ok)
				fail = 135u;
		}
	}
	if (tgt_ok && embac_i2c_target_deinit(&tgt) != EMBAC_OK)
		ok = false;
	if (ctrl_ok && embac_i2c_controller_deinit(&ctrl) != EMBAC_OK)
		ok = false;
	embac_hil_record(13u, ok, ok ? 0u : fail);
}

static void test_lb_spi(const embac_clocks_t* clocks) {
	static const embac_spi_mode_t modes[4] = {
	    EMBAC_SPI_MODE_0, EMBAC_SPI_MODE_1, EMBAC_SPI_MODE_2, EMBAC_SPI_MODE_3};
	bool ok = true;
	uint32_t fail = 140u;

	/* 1. All 4 SPI CPOL/CPHA modes at 1 MHz */
	for (unsigned m = 0u; m < 4u && ok; ++m) {
		embac_spi_controller_t spi = {0};
		embac_spi_controller_config_t scfg =
		    embac_spi_controller_config(HIL_LB_SPI);
		embac_spi_controller_with_clocks(&scfg, clocks);
		embac_spi_controller_with_sck_pin(&scfg, HIL_LB_SPI_SCK);
		embac_spi_controller_with_mosi_pin(&scfg, HIL_LB_SPI_MOSI);
		embac_spi_controller_with_miso_pin(&scfg, HIL_LB_SPI_MISO);
		embac_spi_controller_with_frequency_hz(&scfg, 1000000u);
		embac_spi_controller_with_mode(&scfg, modes[m]);
		if (embac_spi_controller_build(&scfg, &spi) != EMBAC_OK) {
			ok = false;
			fail = 141u;
			break;
		}
		embac_nrf_grtc_sleep_us(20u);
		uint8_t tx[16], rx[16] = {0};
		fill_pattern(tx, sizeof(tx), (uint8_t)(0x40u + m));
		ok = embac_spi_controller_transfer(&spi, tx, rx, sizeof(tx), 50u) ==
		         EMBAC_OK &&
		     bytes_eq(tx, rx, sizeof(tx));
		if (!ok)
			fail = 142u + m;
		if (embac_spi_controller_deinit(&spi) != EMBAC_OK)
			ok = false;
	}

	/* 2. Max peripheral-domain speed (8 MHz) 128B EasyDMA + LSB_FIRST + TX/RX-only + canaries */
	if (ok) {
		embac_spi_controller_t spi = {0};
		embac_spi_controller_config_t scfg =
		    embac_spi_controller_config(HIL_LB_SPI);
		embac_spi_controller_with_clocks(&scfg, clocks);
		embac_spi_controller_with_sck_pin(&scfg, HIL_LB_SPI_SCK);
		embac_spi_controller_with_mosi_pin(&scfg, HIL_LB_SPI_MOSI);
		embac_spi_controller_with_miso_pin(&scfg, HIL_LB_SPI_MISO);
		embac_spi_controller_with_frequency_hz(&scfg, 8000000u);
		embac_spi_controller_with_mode(&scfg, EMBAC_SPI_MODE_0);
		embac_spi_controller_with_bit_order(&scfg, EMBAC_SPI_LSB_FIRST);
		uint8_t tx[128], rx_arena[132];
		fill_pattern(tx, sizeof(tx), 0xB3u);
		for (size_t i = 0u; i < sizeof(rx_arena); ++i)
			rx_arena[i] = 0x77u;

		ok = embac_spi_controller_build(&scfg, &spi) == EMBAC_OK &&
		     embac_spi_controller_transfer(&spi, tx, &rx_arena[2], 128u, 50u) ==
		         EMBAC_OK &&
		     bytes_eq(tx, &rx_arena[2], 128u) && rx_arena[0] == 0x77u &&
		     rx_arena[1] == 0x77u && rx_arena[130] == 0x77u &&
		     rx_arena[131] == 0x77u &&
		     embac_spi_controller_transfer(&spi, tx, NULL, 16u, 50u) ==
		         EMBAC_OK &&
		     embac_spi_controller_transfer(&spi, NULL, &rx_arena[2], 16u,
		                                   50u) == EMBAC_OK;
		if (!ok)
			fail = 148u;
		if (embac_spi_controller_deinit(&spi) != EMBAC_OK)
			ok = false;
	}

	embac_hil_record(14u, ok, ok ? 0u : fail);
}

static bool check_exti_polarity(embac_gpio_output_t* drv,
                                embac_exti_edge_t edge, uint32_t pulses,
                                uint32_t expected_events) {
	embac_exti_input_t in = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_LB_GPIO_EXTI);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_NONE);
	embac_exti_input_with_edge(&ecfg, edge);
	embac_exti_input_with_interrupt_priority(&ecfg, 2u);
	if (embac_gpio_output_write(drv, EMBAC_GPIO_LOW) != EMBAC_OK)
		return false;
	embac_nrf_grtc_sleep_us(50u);
	if (embac_exti_input_build(&ecfg, &in) != EMBAC_OK)
		return false;
	embac_nrf_grtc_sleep_us(50u);
	uint32_t base = in._events;
	for (uint32_t i = 0u; i < pulses; ++i) {
		(void)embac_gpio_output_write(drv, EMBAC_GPIO_HIGH);
		embac_nrf_grtc_sleep_us(40u);
		(void)embac_gpio_output_write(drv, EMBAC_GPIO_LOW);
		embac_nrf_grtc_sleep_us(40u);
	}
	uint32_t delta = in._events - base;
	bool ok = delta == expected_events;
	if (edge == EMBAC_EXTI_BOTH_EDGES) {
		ok = ok &&
		     embac_exti_input_wait_for_level(&in, EMBAC_GPIO_LOW, 10u) ==
		         EMBAC_OK &&
		     embac_exti_input_wait_for_level(&in, EMBAC_GPIO_HIGH, 5u) ==
		         EMBAC_ERROR_TIMEOUT;
	}
	if (embac_exti_input_deinit(&in) != EMBAC_OK)
		ok = false;
	return ok;
}

static void test_lb_gpio_exti(void) {
	embac_gpio_output_t drv = {0};
	embac_gpio_output_config_t ocfg = embac_gpio_output_config(HIL_LB_GPIO_OUT);
	embac_gpio_output_with_initial_level(&ocfg, EMBAC_GPIO_LOW);
	bool drv_ok = embac_gpio_output_build(&ocfg, &drv) == EMBAC_OK;
	bool ok = drv_ok &&
	          check_exti_polarity(&drv, EMBAC_EXTI_RISING_EDGE, 5u, 5u) &&
	          check_exti_polarity(&drv, EMBAC_EXTI_FALLING_EDGE, 5u, 5u) &&
	          check_exti_polarity(&drv, EMBAC_EXTI_BOTH_EDGES, 5u, 10u);
	if (drv_ok && embac_gpio_output_deinit(&drv) != EMBAC_OK)
		ok = false;
	embac_hil_record(15u, ok, ok ? 0u : 15u);
}

static uint32_t count_pwm_edges(const embac_clocks_t* clocks, uint32_t freq_hz,
                                uint16_t duty, uint32_t window_us, bool* ok) {
	embac_exti_input_t in = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_LB_GPIO_EXTI);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_NONE);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_RISING_EDGE);
	embac_exti_input_with_interrupt_priority(&ecfg, 2u);

	embac_pwm_t pwm = {0};
	embac_pwm_config_t pcfg = embac_pwm_config(EMBAC_PWM20);
	embac_pwm_with_clocks(&pcfg, clocks);
	embac_pwm_with_pin(&pcfg, HIL_LB_GPIO_OUT);
	embac_pwm_with_frequency_hz(&pcfg, freq_hz);
	embac_pwm_with_duty_permille(&pcfg, duty);

	bool in_ok = embac_exti_input_build(&ecfg, &in) == EMBAC_OK;
	bool pwm_ok = embac_pwm_build(&pcfg, &pwm) == EMBAC_OK;
	uint32_t edges = 0u;
	if (in_ok && pwm_ok) {
		embac_nrf_grtc_sleep_us(3000u);
		uint32_t e0 = in._events;
		embac_nrf_grtc_sleep_us(window_us);
		edges = in._events - e0;
		/* Test dynamic duty update to 0% quiesces switching */
		if (duty > 0u) {
			if (embac_pwm_set_duty_permille(&pwm, 0u) != EMBAC_OK)
				*ok = false;
			embac_nrf_grtc_sleep_us(3000u);
			uint32_t q0 = in._events;
			embac_nrf_grtc_sleep_us(10000u);
			if (in._events != q0)
				*ok = false;
		}
	} else {
		*ok = false;
	}
	if (pwm_ok && embac_pwm_deinit(&pwm) != EMBAC_OK)
		*ok = false;
	if (in_ok && embac_exti_input_deinit(&in) != EMBAC_OK)
		*ok = false;
	return edges;
}

static void test_lb_pwm_freq(const embac_clocks_t* clocks) {
	bool ok = true;
	uint32_t e1k = count_pwm_edges(clocks, 1000u, 500u, 30000u, &ok);
	uint32_t e4k = count_pwm_edges(clocks, 4000u, 500u, 30000u, &ok);
	ok = ok && e1k >= 22u && e1k <= 38u && e4k >= 90u && e4k <= 150u &&
	     e4k > e1k * 3u;
	embac_hil_record(16u, ok, ok ? 0u : ((e4k << 16u) | e1k));
}

static bool sample_adc_res(const embac_clocks_t* clocks, uint8_t bits,
                           uint16_t* out) {
	embac_adc_t adc = {0};
	embac_adc_config_t acfg = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg, clocks);
	embac_adc_with_pin(&acfg, HIL_LB_ADC_IN);
	embac_adc_with_resolution_bits(&acfg, bits);
	if (embac_adc_build(&acfg, &adc) != EMBAC_OK)
		return false;
	bool ok = embac_adc_read_raw(&adc, out, 50u) == EMBAC_OK;
	if (embac_adc_deinit(&adc) != EMBAC_OK)
		ok = false;
	return ok;
}

static void test_lb_adc_ext(const embac_clocks_t* clocks) {
	embac_gpio_output_t drv = {0};
	embac_gpio_output_config_t ocfg = embac_gpio_output_config(HIL_LB_ADC_DRV);
	embac_gpio_output_with_initial_level(&ocfg, EMBAC_GPIO_LOW);

	bool drv_ok = embac_gpio_output_build(&ocfg, &drv) == EMBAC_OK;
	uint16_t r_low = 0xFFFFu, r8 = 0u, r10 = 0u, r12 = 0u, r14 = 0u;
	bool ok = drv_ok;
	if (ok) {
		embac_nrf_grtc_sleep_us(200u);
		ok = sample_adc_res(clocks, 14u, &r_low) && r_low < 500u &&
		     embac_gpio_output_write(&drv, EMBAC_GPIO_HIGH) == EMBAC_OK;
		embac_nrf_grtc_sleep_us(200u);
		ok = ok && sample_adc_res(clocks, 8u, &r8) &&
		     sample_adc_res(clocks, 10u, &r10) &&
		     sample_adc_res(clocks, 12u, &r12) &&
		     sample_adc_res(clocks, 14u, &r14) && r8 >= 60u &&
		     r10 > (uint16_t)(r8 * 3u) && r12 > (uint16_t)(r10 * 3u) &&
		     r14 > (uint16_t)(r12 * 3u) && r14 < 16384u;
	}
	if (drv_ok && embac_gpio_output_deinit(&drv) != EMBAC_OK)
		ok = false;
	embac_hil_record(17u, ok, ok ? 0u : (((uint32_t)r14 << 16u) | r8));
}

static volatile uint32_t storm_timer_ticks;
static void on_storm_timer(void* user) {
	(void)user;
	++storm_timer_ticks;
}

static void test_lb_concurrent_dma_irq_storm(const embac_clocks_t* clocks) {
	/* Run 5 EasyDMA engines + 4 distinct NVIC IRQs across priorities 2, 3, 5:
	 *   - PWM20 EasyDMA (2 kHz on P1.04) -> GPIOTE20_1_IRQn (prio 2) on P1.05
	 *   - TWIM21 (P3.02/03) <-> TWIS22 SERIAL22_IRQn (prio 3) on P3.04/05
	 *   - UARTE20 SERIAL20_IRQn (prio 5) 128B full-duplex EasyDMA on P3.00/01
	 *   - SAADC 14-bit EasyDMA on P1.06 (P1.13 HIGH)
	 *   - embac_timer + embac_loop driven by GRTC timebase
	 */
	embac_exti_input_t exti = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_LB_GPIO_EXTI);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_NONE);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_RISING_EDGE);
	embac_exti_input_with_interrupt_priority(&ecfg, 2u);

	embac_pwm_t pwm = {0};
	embac_pwm_config_t pcfg = embac_pwm_config(EMBAC_PWM20);
	embac_pwm_with_clocks(&pcfg, clocks);
	embac_pwm_with_pin(&pcfg, HIL_LB_GPIO_OUT);
	embac_pwm_with_frequency_hz(&pcfg, 2000u);
	embac_pwm_with_duty_permille(&pcfg, 500u);

	/* Use UARTE20 (slot 1) on P3.00/P3.01 so slot 2 is free for TWIM21! */
	embac_uart_t uart = {0};
	embac_uart_config_t ucfg = embac_uart_config(EMBAC_UARTE20);
	embac_uart_with_clocks(&ucfg, clocks);
	embac_uart_with_tx_pin(&ucfg, HIL_LB_UART_TX);
	embac_uart_with_rx_pin(&ucfg, HIL_LB_UART_RX);
	embac_uart_with_baudrate(&ucfg, 460800u);
	embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_DMA);
	embac_uart_with_interrupt_priority(&ucfg, 5u);

	embac_i2c_controller_t i2c_ctrl = {0};
	embac_i2c_controller_config_t ccfg =
	    embac_i2c_controller_config(HIL_LB_I2C_CTRL);
	embac_i2c_controller_with_clocks(&ccfg, clocks);
	embac_i2c_controller_with_scl_pin(&ccfg, HIL_LB_I2C_CTRL_SCL);
	embac_i2c_controller_with_sda_pin(&ccfg, HIL_LB_I2C_CTRL_SDA);
	embac_i2c_controller_with_bus_frequency_hz(&ccfg, 400000u);
	embac_i2c_controller_with_internal_pullups(&ccfg, true);

	embac_i2c_target_t i2c_tgt = {0};
	embac_i2c_target_config_t tcfg = embac_i2c_target_config(HIL_LB_I2C_TGT);
	embac_i2c_target_with_clocks(&tcfg, clocks);
	embac_i2c_target_with_scl_pin(&tcfg, HIL_LB_I2C_TGT_SCL);
	embac_i2c_target_with_sda_pin(&tcfg, HIL_LB_I2C_TGT_SDA);
	embac_i2c_target_with_address_7bit(&tcfg, 0x3Cu);
	embac_i2c_target_with_internal_pullups(&tcfg, true);

	embac_gpio_output_t adc_drv = {0};
	embac_gpio_output_config_t gcfg = embac_gpio_output_config(HIL_LB_ADC_DRV);
	embac_gpio_output_with_initial_level(&gcfg, EMBAC_GPIO_HIGH);

	embac_adc_t adc = {0};
	embac_adc_config_t acfg = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg, clocks);
	embac_adc_with_pin(&acfg, HIL_LB_ADC_IN);
	embac_adc_with_resolution_bits(&acfg, 14u);

	embac_loop_t loop = {0};
	embac_loop_item_t items[16];
	embac_timer_queue_t tq = {0};
	embac_timer_t tmr = {0};
	storm_timer_ticks = 0u;

	bool exti_ok = embac_exti_input_build(&ecfg, &exti) == EMBAC_OK;
	bool pwm_ok = embac_pwm_build(&pcfg, &pwm) == EMBAC_OK;
	bool uart_ok = embac_uart_build(&ucfg, &uart) == EMBAC_OK;
	bool ctrl_ok = embac_i2c_controller_build(&ccfg, &i2c_ctrl) == EMBAC_OK;
	bool tgt_ok = embac_i2c_target_build(&tcfg, &i2c_tgt) == EMBAC_OK;
	bool g_ok = embac_gpio_output_build(&gcfg, &adc_drv) == EMBAC_OK;
	bool adc_ok = embac_adc_build(&acfg, &adc) == EMBAC_OK;

	uint32_t fail = 180u;
	bool ok = exti_ok && pwm_ok && uart_ok && ctrl_ok && tgt_ok && g_ok &&
	          adc_ok &&
	          embac_loop_init(&loop, items, 16u, NULL, NULL) == EMBAC_OK &&
	          embac_timer_queue_init(&tq, &loop) == EMBAC_OK &&
	          embac_timer_start_periodic(&tq, &tmr, 3u, on_storm_timer, NULL) ==
	              EMBAC_OK;

	uint8_t tgt_rx[24] = {0};
	if (ok) {
		embac_nrf_grtc_sleep_us(200u);
		ok = embac_i2c_target_listen(&i2c_tgt, tgt_rx, sizeof(tgt_rx), 3u) ==
		     EMBAC_OK;
		uint32_t e0 = exti._events;

		for (unsigned burst = 0u; burst < 4u && ok; ++burst) {
			uint8_t utx[128], urx[128] = {0};
			fill_pattern(utx, sizeof(utx), (uint8_t)(0x50u + burst));
			lb_tx_done = false;
			lb_rx_done = false;
			ok = embac_uart_read_async(&uart, urx, sizeof(urx), on_lb_rx,
			                           NULL) == EMBAC_OK &&
			     embac_uart_write_async(&uart, utx, sizeof(utx), on_lb_tx,
			                            NULL) == EMBAC_OK;

			/* While UARTE20 EasyDMA + PWM20/GPIOTE20 IRQs are actively firing,
			 * run two 16B I2C write+read DMA cycles and a 14-bit SAADC sample! */
			for (unsigned k = 0u; k < 2u && ok; ++k) {
				uint8_t itx[16], irsp[16], irx[16] = {0};
				fill_pattern(itx, sizeof(itx),
				             (uint8_t)(0xA0u + burst * 4u + k));
				fill_pattern(irsp, sizeof(irsp),
				             (uint8_t)(0xD0u + burst * 4u + k));
				size_t xfer = 0u, req_len = 0u;
				embac_status_t req_st = EMBAC_ERROR_IO;

				ok = embac_i2c_controller_write(&i2c_ctrl, 0x3Cu, itx,
				                                sizeof(itx), &xfer,
				                                50u) == EMBAC_OK &&
				     xfer == sizeof(itx);
				uint32_t s0 = embac_time_now_ms();
				embac_status_t st = EMBAC_ERROR_RESOURCE_BUSY;
				while (ok && st == EMBAC_ERROR_RESOURCE_BUSY &&
				       (uint32_t)(embac_time_now_ms() - s0) < 50u)
					st = embac_i2c_target_request(&i2c_tgt, &req_len, &req_st);
				ok = ok && st == EMBAC_OK && req_st == EMBAC_OK &&
				     req_len == sizeof(itx) &&
				     bytes_eq(tgt_rx, itx, sizeof(itx)) &&
				     embac_i2c_target_respond(&i2c_tgt, irsp, sizeof(irsp)) ==
				         EMBAC_OK &&
				     embac_i2c_controller_read(&i2c_ctrl, 0x3Cu, irx,
				                               sizeof(irx), &xfer,
				                               50u) == EMBAC_OK &&
				     xfer == sizeof(irx) && bytes_eq(irx, irsp, sizeof(irx));
				if (!ok)
					fail = 181u;
			}

			uint16_t adc_raw = 0u;
			ok = ok && embac_adc_read_raw(&adc, &adc_raw, 50u) == EMBAC_OK &&
			     adc_raw > 5000u;
			if (!ok && fail == 180u)
				fail = 182u;

			uint32_t ustart = embac_time_now_ms();
			while (ok && (!lb_tx_done || !lb_rx_done) &&
			       (uint32_t)(embac_time_now_ms() - ustart) < 50u) {
				(void)embac_timer_queue_poll(&tq);
				(void)embac_loop_drain(&loop);
			}
			ok = ok && lb_tx_done && lb_rx_done && lb_tx_status == EMBAC_OK &&
			     lb_rx_status == EMBAC_OK && lb_rx_len == sizeof(urx) &&
			     bytes_eq(utx, urx, sizeof(utx));
			if (!ok && fail == 180u)
				fail = 183u;

			embac_nrf_grtc_sleep_us(2000u);
			(void)embac_timer_queue_poll(&tq);
			(void)embac_loop_drain(&loop);
		}

		(void)embac_timer_cancel(&tq, &tmr);
		uint32_t total_edges = exti._events - e0;
		ok = ok && total_edges >= 10u && storm_timer_ticks >= 2u;
		if (!ok && fail == 180u)
			fail = 184u;
	}

	if (adc_ok && embac_adc_deinit(&adc) != EMBAC_OK)
		ok = false;
	if (g_ok && embac_gpio_output_deinit(&adc_drv) != EMBAC_OK)
		ok = false;
	if (tgt_ok && embac_i2c_target_deinit(&i2c_tgt) != EMBAC_OK)
		ok = false;
	if (ctrl_ok && embac_i2c_controller_deinit(&i2c_ctrl) != EMBAC_OK)
		ok = false;
	if (uart_ok && embac_uart_deinit(&uart) != EMBAC_OK)
		ok = false;
	if (pwm_ok && embac_pwm_deinit(&pwm) != EMBAC_OK)
		ok = false;
	if (exti_ok && embac_exti_input_deinit(&exti) != EMBAC_OK)
		ok = false;

	embac_hil_record(18u, ok, ok ? 0u : fail);
}

void embac_hil_run_loopback_suite(void) {
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	embac_clocks_with_system_source(&ccfg, EMBAC_CLOCK_SOURCE_PLL);
	embac_clocks_with_hf_crystal_hz(&ccfg, 32000000u);
	embac_clocks_with_startup_timeout_ms(&ccfg, 200u);
	if (embac_clocks_build(&ccfg, &clocks) != EMBAC_OK)
		return;
	test_lb_uart(&clocks);
	test_lb_i2c(&clocks);
	test_lb_spi(&clocks);
	test_lb_gpio_exti();
	test_lb_pwm_freq(&clocks);
	test_lb_adc_ext(&clocks);
	test_lb_concurrent_dma_irq_storm(&clocks);
	(void)embac_clocks_deinit(&clocks);
	embac_hil_finish();
}
