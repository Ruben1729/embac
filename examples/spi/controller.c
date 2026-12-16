/* C11 SPI controller example; compile against the selected embac device. */
#include <embac/hal/spi.h>
#include <stddef.h>
#include <stdint.h>

embac_status_t example_spi_open(embac_spi_instance_t instance,
                                const embac_clocks_t* clocks,
                                embac_pin_t sck_pin, embac_pin_t mosi_pin,
                                embac_pin_t miso_pin, uint32_t frequency_hz,
                                embac_spi_mode_t mode,
                                embac_spi_controller_t* spi) {
	embac_spi_controller_config_t config =
	    embac_spi_controller_config(instance);
	embac_spi_controller_with_clocks(&config, clocks);
	embac_spi_controller_with_sck_pin(&config, sck_pin);
	embac_spi_controller_with_mosi_pin(&config, mosi_pin);
	embac_spi_controller_with_miso_pin(&config, miso_pin);
	embac_spi_controller_with_frequency_hz(&config, frequency_hz);
	embac_spi_controller_with_mode(&config, mode);
	embac_spi_controller_with_bit_order(&config, EMBAC_SPI_MSB_FIRST);
	return embac_spi_controller_build(&config, spi);
}

embac_status_t example_spi_exchange(embac_spi_controller_t* spi,
                                    const uint8_t* tx, uint8_t* rx,
                                    size_t length, uint32_t timeout_ms) {
	return embac_spi_controller_transfer(spi, tx, rx, length, timeout_ms);
}
