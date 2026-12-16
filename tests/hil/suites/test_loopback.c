/* Wired 6-jumper PCA10184 HIL loopback suite (Tests 12..17):
 *   Test 12: UARTE21 async IRQ loopback + abort (P3.00 <-> P3.01)
 *   Test 13: TWIM21 <-> TWIS22 real 100 kHz I2C bus + NACK (P3.02/03 <-> P3.04/05)
 *   Test 14: SPIM21 peripheral-domain loopback Modes 0..3 (P1.02 <-> P1.03)
 *   Test 15: GPIO push-pull -> GPIOTE20 EXTI edges + wait_for_level (P1.04 <-> P1.05)
 *   Test 16: PWM20 1 kHz waveform -> GPIOTE20 edge-count (P1.04 <-> P1.05)
 *   Test 17: GPIO rail drive -> External SAADC AIN4 (P1.13 <-> P1.06)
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

static void test_lb_uart(const embac_clocks_t* clocks) {
	embac_uart_t uart = {0};
	embac_uart_config_t cfg = embac_uart_config(HIL_LB_UART);
	embac_uart_with_clocks(&cfg, clocks);
	embac_uart_with_tx_pin(&cfg, HIL_LB_UART_TX);
	embac_uart_with_rx_pin(&cfg, HIL_LB_UART_RX);
	embac_uart_with_baudrate(&cfg, 115200u);
	embac_uart_with_mode(&cfg, EMBAC_UART_MODE_INTERRUPT);
	embac_uart_with_interrupt_priority(&cfg, 3u);

	uint32_t fail = 12u;
	bool ok = embac_uart_build(&cfg, &uart) == EMBAC_OK;
	if (ok) {
		uint8_t tx[12] = {'e', 'm', 'b', 'a', 'c', '-',
		                  'u', 'a', 'r', 't', '2', '1'};
		uint8_t rx[12] = {0};
		lb_tx_done = false;
		lb_rx_done = false;
		ok = embac_uart_read_async(&uart, rx, sizeof(rx), on_lb_rx, NULL) ==
		         EMBAC_OK &&
		     embac_uart_write_async(&uart, tx, sizeof(tx), on_lb_tx, NULL) ==
		         EMBAC_OK;
		uint32_t start = embac_time_now_ms();
		while (ok && (!lb_tx_done || !lb_rx_done) &&
		       (uint32_t)(embac_time_now_ms() - start) < 100u) {
		}
		if (!ok || !lb_tx_done || !lb_rx_done || lb_tx_status != EMBAC_OK ||
		    lb_rx_status != EMBAC_OK || lb_tx_len != sizeof(tx) ||
		    lb_rx_len != sizeof(rx) || !bytes_eq(tx, rx, sizeof(tx))) {
			ok = false;
			fail = (uint32_t)(lb_rx_len ? lb_rx_len : 120u);
		}
		/* Also test embac_uart_abort cancels an idle RX cleanly. */
		if (ok) {
			lb_rx_done = false;
			ok = embac_uart_read_async(&uart, rx, sizeof(rx), on_lb_rx,
			                           NULL) == EMBAC_OK &&
			     embac_uart_abort(&uart, 20u) == EMBAC_OK && lb_rx_done &&
			     lb_rx_status == EMBAC_ERROR_CANCELLED;
			if (!ok)
				fail = 121u;
		}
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
	embac_i2c_controller_with_bus_frequency_hz(&ccfg, 100000u);
	embac_i2c_controller_with_internal_pullups(&ccfg, true);

	embac_i2c_target_t tgt = {0};
	embac_i2c_target_config_t tcfg = embac_i2c_target_config(HIL_LB_I2C_TGT);
	embac_i2c_target_with_clocks(&tcfg, clocks);
	embac_i2c_target_with_scl_pin(&tcfg, HIL_LB_I2C_TGT_SCL);
	embac_i2c_target_with_sda_pin(&tcfg, HIL_LB_I2C_TGT_SDA);
	embac_i2c_target_with_address_7bit(&tcfg, 0x2Au);
	embac_i2c_target_with_internal_pullups(&tcfg, true);

	uint32_t fail = 13u;
	bool ctrl_ok = embac_i2c_controller_build(&ccfg, &ctrl) == EMBAC_OK;
	bool tgt_ok = embac_i2c_target_build(&tcfg, &tgt) == EMBAC_OK;
	bool ok = ctrl_ok && tgt_ok;
	if (ok) {
		uint8_t tgt_rx[8] = {0};
		uint8_t ctrl_tx[4] = {0x11u, 0x22u, 0x33u, 0x44u};
		uint8_t tgt_tx[4] = {0xAAu, 0xBBu, 0xCCu, 0xDDu};
		uint8_t ctrl_rx[4] = {0};
		size_t xfer = 0u, req_len = 0u;
		embac_status_t req_st = EMBAC_ERROR_IO;

		embac_nrf_grtc_sleep_us(200u);
		ok = embac_i2c_target_listen(&tgt, tgt_rx, sizeof(tgt_rx), 3u) ==
		     EMBAC_OK;
		if (!ok)
			fail = 130u;

		if (ok) {
			embac_status_t st = embac_i2c_controller_write(
			    &ctrl, 0x2Au, ctrl_tx, sizeof(ctrl_tx), &xfer, 50u);
			ok = st == EMBAC_OK && xfer == sizeof(ctrl_tx);
			if (!ok)
				fail = 131u + (uint32_t)st;
		}
		if (ok) {
			uint32_t start = embac_time_now_ms();
			embac_status_t st = EMBAC_ERROR_RESOURCE_BUSY;
			while (st == EMBAC_ERROR_RESOURCE_BUSY &&
			       (uint32_t)(embac_time_now_ms() - start) < 50u) {
				st = embac_i2c_target_request(&tgt, &req_len, &req_st);
			}
			ok = st == EMBAC_OK && req_st == EMBAC_OK &&
			     req_len == sizeof(ctrl_tx) &&
			     bytes_eq(tgt_rx, ctrl_tx, sizeof(ctrl_tx));
			if (!ok)
				fail = 132u;
		}
		if (ok) {
			ok = embac_i2c_target_respond(&tgt, tgt_tx, sizeof(tgt_tx)) ==
			     EMBAC_OK;
			if (!ok)
				fail = 133u;
		}
		if (ok) {
			embac_status_t st = embac_i2c_controller_read(
			    &ctrl, 0x2Au, ctrl_rx, sizeof(ctrl_rx), &xfer, 50u);
			ok = st == EMBAC_OK && xfer == sizeof(ctrl_rx) &&
			     bytes_eq(ctrl_rx, tgt_tx, sizeof(ctrl_rx));
			if (!ok)
				fail = 134u;
		}
		if (ok) {
			/* Unaddressed 7-bit address must produce a real NACK. */
			embac_status_t st = embac_i2c_controller_write(
			    &ctrl, 0x55u, ctrl_tx, 1u, &xfer, 50u);
			ok = st == EMBAC_ERROR_NACK;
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
	uint32_t fail = 14u;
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
			fail = 140u + m;
			break;
		}
		embac_nrf_grtc_sleep_us(50u);
		uint8_t tx[8] = {0xA5u, 0x5Au, (uint8_t)(0x10u + m), 0xFFu,
		                 0x00u, 0x3Cu, 0xC3u, 0x7Eu};
		uint8_t rx[8] = {0};
		embac_status_t st =
		    embac_spi_controller_transfer(&spi, tx, rx, sizeof(tx), 50u);
		if (st != EMBAC_OK || !bytes_eq(tx, rx, sizeof(tx))) {
			ok = false;
			fail = ((uint32_t)st << 24u) |
			       ((NRF_SPIM21->DMA.RX.AMOUNT & 0xffu) << 16u) |
			       ((uint32_t)rx[0] << 8u) | m;
		}
		if (embac_spi_controller_deinit(&spi) != EMBAC_OK)
			ok = false;
	}
	embac_hil_record(14u, ok, ok ? 0u : fail);
}

static void test_lb_gpio_exti(void) {
	embac_gpio_output_t drv = {0};
	embac_gpio_output_config_t ocfg = embac_gpio_output_config(HIL_LB_GPIO_OUT);
	embac_gpio_output_with_initial_level(&ocfg, EMBAC_GPIO_LOW);

	embac_exti_input_t in = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_LB_GPIO_EXTI);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_NONE);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_BOTH_EDGES);
	embac_exti_input_with_interrupt_priority(&ecfg, 3u);

	bool drv_ok = embac_gpio_output_build(&ocfg, &drv) == EMBAC_OK;
	bool in_ok = embac_exti_input_build(&ecfg, &in) == EMBAC_OK;
	bool ok = drv_ok && in_ok;
	if (ok) {
		embac_nrf_grtc_sleep_us(50u);
		uint32_t base_events = in._events;
		for (unsigned i = 0u; i < 4u; ++i) {
			(void)embac_gpio_output_write(&drv, EMBAC_GPIO_HIGH);
			embac_nrf_grtc_sleep_us(50u);
			(void)embac_gpio_output_write(&drv, EMBAC_GPIO_LOW);
			embac_nrf_grtc_sleep_us(50u);
		}
		uint32_t delta = in._events - base_events;
		ok = delta == 8u &&
		     embac_exti_input_wait_for_level(&in, EMBAC_GPIO_LOW, 10u) ==
		         EMBAC_OK;
	}
	if (in_ok && embac_exti_input_deinit(&in) != EMBAC_OK)
		ok = false;
	if (drv_ok && embac_gpio_output_deinit(&drv) != EMBAC_OK)
		ok = false;
	embac_hil_record(15u, ok, ok ? 0u : 15u);
}

static void test_lb_pwm_freq(const embac_clocks_t* clocks) {
	embac_exti_input_t in = {0};
	embac_exti_input_config_t ecfg = embac_exti_input_config(HIL_LB_GPIO_EXTI);
	embac_exti_input_with_pull(&ecfg, EMBAC_GPIO_PULL_NONE);
	embac_exti_input_with_edge(&ecfg, EMBAC_EXTI_RISING_EDGE);
	embac_exti_input_with_interrupt_priority(&ecfg, 3u);

	embac_pwm_t pwm = {0};
	embac_pwm_config_t pcfg = embac_pwm_config(EMBAC_PWM20);
	embac_pwm_with_clocks(&pcfg, clocks);
	embac_pwm_with_pin(&pcfg, HIL_LB_GPIO_OUT);
	embac_pwm_with_frequency_hz(&pcfg, 1000u);
	embac_pwm_with_duty_permille(&pcfg, 500u);

	bool in_ok = embac_exti_input_build(&ecfg, &in) == EMBAC_OK;
	bool pwm_ok = embac_pwm_build(&pcfg, &pwm) == EMBAC_OK;
	bool ok = in_ok && pwm_ok;
	uint32_t edges = 0u;
	if (ok) {
		embac_nrf_grtc_sleep_us(5000u);
		uint32_t e0 = in._events;
		embac_nrf_grtc_sleep_us(50000u);
		edges = in._events - e0;
		ok = edges >= 40u && edges <= 60u;
	}
	if (pwm_ok && embac_pwm_deinit(&pwm) != EMBAC_OK)
		ok = false;
	if (in_ok && embac_exti_input_deinit(&in) != EMBAC_OK)
		ok = false;
	embac_hil_record(16u, ok, ok ? 0u : (edges ? edges : 16u));
}

static void test_lb_adc_ext(const embac_clocks_t* clocks) {
	embac_gpio_output_t drv = {0};
	embac_gpio_output_config_t ocfg = embac_gpio_output_config(HIL_LB_ADC_DRV);
	embac_gpio_output_with_initial_level(&ocfg, EMBAC_GPIO_LOW);

	embac_adc_t adc = {0};
	embac_adc_config_t acfg = embac_adc_config(EMBAC_SAADC);
	embac_adc_with_clocks(&acfg, clocks);
	embac_adc_with_pin(&acfg, HIL_LB_ADC_IN);
	embac_adc_with_resolution_bits(&acfg, 14u);

	bool drv_ok = embac_gpio_output_build(&ocfg, &drv) == EMBAC_OK;
	bool adc_ok = embac_adc_build(&acfg, &adc) == EMBAC_OK;
	bool ok = drv_ok && adc_ok;
	uint16_t raw_low = 0xFFFFu, raw_high = 0u;
	if (ok) {
		embac_nrf_grtc_sleep_us(200u);
		ok = embac_adc_read_raw(&adc, &raw_low, 50u) == EMBAC_OK &&
		     embac_gpio_output_write(&drv, EMBAC_GPIO_HIGH) == EMBAC_OK;
		embac_nrf_grtc_sleep_us(200u);
		ok = ok && embac_adc_read_raw(&adc, &raw_high, 50u) == EMBAC_OK &&
		     raw_low < 500u && raw_high > 5000u && raw_high < 16384u;
	}
	if (adc_ok && embac_adc_deinit(&adc) != EMBAC_OK)
		ok = false;
	if (drv_ok && embac_gpio_output_deinit(&drv) != EMBAC_OK)
		ok = false;
	embac_hil_record(17u, ok,
	                 ok ? 0u : (((uint32_t)raw_high << 16u) | raw_low));
}

void embac_hil_run_loopback_suite(void) {
	embac_clocks_t clocks = {0};
	embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
	if (embac_clocks_build(&ccfg, &clocks) != EMBAC_OK)
		return;
	test_lb_uart(&clocks);
	test_lb_i2c(&clocks);
	test_lb_spi(&clocks);
	test_lb_gpio_exti();
	test_lb_pwm_freq(&clocks);
	test_lb_adc_ext(&clocks);
	(void)embac_clocks_deinit(&clocks);
	embac_hil_finish();
}
