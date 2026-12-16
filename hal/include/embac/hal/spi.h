/* embac: C11 SPI controller interface. */
#ifndef EMBAC_HAL_SPI_H
#define EMBAC_HAL_SPI_H

#include "gpio.h"

typedef enum {
	EMBAC_SPI_MODE_0 = 0,
	EMBAC_SPI_MODE_1 = 1,
	EMBAC_SPI_MODE_2 = 2,
	EMBAC_SPI_MODE_3 = 3
} embac_spi_mode_t;

typedef enum {
	EMBAC_SPI_MSB_FIRST = 0,
	EMBAC_SPI_LSB_FIRST = 1
} embac_spi_bit_order_t;

typedef struct {
	embac_spi_instance_t instance;
	const embac_clocks_t* clocks;
	embac_pin_t sck_pin, mosi_pin, miso_pin;
	uint32_t frequency_hz;
	embac_spi_mode_t mode;
	embac_spi_bit_order_t bit_order;
} embac_spi_controller_config_t;

typedef struct {
	const void* _self;
	embac_spi_instance_t _instance;
	const embac_clocks_t* _clocks;
	embac_pin_t _pins[3];
	uint8_t _pin_count;
	bool _busy;
} embac_spi_controller_t;

static inline embac_spi_controller_config_t embac_spi_controller_config(
    embac_spi_instance_t instance) {
	return (embac_spi_controller_config_t){.instance = instance,
	                                       .sck_pin = EMBAC_PIN_NONE,
	                                       .mosi_pin = EMBAC_PIN_NONE,
	                                       .miso_pin = EMBAC_PIN_NONE,
	                                       .frequency_hz = 1000000u,
	                                       .mode = EMBAC_SPI_MODE_0,
	                                       .bit_order = EMBAC_SPI_MSB_FIRST};
}
static inline void embac_spi_controller_with_clocks(
    embac_spi_controller_config_t* config, const embac_clocks_t* value) {
	if (config)
		config->clocks = value;
}
static inline void embac_spi_controller_with_sck_pin(
    embac_spi_controller_config_t* config, embac_pin_t value) {
	if (config)
		config->sck_pin = value;
}
static inline void embac_spi_controller_with_mosi_pin(
    embac_spi_controller_config_t* config, embac_pin_t value) {
	if (config)
		config->mosi_pin = value;
}
static inline void embac_spi_controller_with_miso_pin(
    embac_spi_controller_config_t* config, embac_pin_t value) {
	if (config)
		config->miso_pin = value;
}
static inline void embac_spi_controller_with_frequency_hz(
    embac_spi_controller_config_t* config, uint32_t value) {
	if (config)
		config->frequency_hz = value;
}
static inline void embac_spi_controller_with_mode(
    embac_spi_controller_config_t* config, embac_spi_mode_t value) {
	if (config)
		config->mode = value;
}
static inline void embac_spi_controller_with_bit_order(
    embac_spi_controller_config_t* config, embac_spi_bit_order_t value) {
	if (config)
		config->bit_order = value;
}

embac_status_t embac_spi_controller_build(
    const embac_spi_controller_config_t* config,
    embac_spi_controller_t* driver);
embac_status_t embac_spi_controller_deinit(embac_spi_controller_t* driver);
embac_status_t embac_spi_controller_transfer(embac_spi_controller_t* driver,
                                             const uint8_t* tx, uint8_t* rx,
                                             size_t length,
                                             uint32_t timeout_ms);

#endif
