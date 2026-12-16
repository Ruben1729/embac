#include <embac/hal/adc.h>
#include <embac/hal/flash.h>
#include <embac/hal/pwm.h>
#include <embac/hal/spi.h>
#include <embac/hal/wdt.h>

embac_status_t embac_spi_controller_build(
    const embac_spi_controller_config_t* config,
    embac_spi_controller_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_spi_controller_deinit(embac_spi_controller_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_spi_controller_transfer(embac_spi_controller_t* driver,
                                             const uint8_t* tx, uint8_t* rx,
                                             size_t length,
                                             uint32_t timeout_ms) {
	(void)driver;
	(void)tx;
	(void)rx;
	(void)length;
	(void)timeout_ms;
	return EMBAC_ERROR_UNSUPPORTED;
}

embac_status_t embac_pwm_build(const embac_pwm_config_t* config,
                               embac_pwm_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_pwm_deinit(embac_pwm_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_pwm_set_duty_permille(embac_pwm_t* driver,
                                           uint16_t duty_permille) {
	(void)driver;
	(void)duty_permille;
	return EMBAC_ERROR_UNSUPPORTED;
}

embac_status_t embac_adc_build(const embac_adc_config_t* config,
                               embac_adc_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_adc_deinit(embac_adc_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_adc_read_raw(embac_adc_t* driver, uint16_t* raw,
                                  uint32_t timeout_ms) {
	(void)driver;
	(void)raw;
	(void)timeout_ms;
	return EMBAC_ERROR_UNSUPPORTED;
}

embac_status_t embac_wdt_build(const embac_wdt_config_t* config,
                               embac_wdt_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_wdt_feed(embac_wdt_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}

embac_status_t embac_flash_build(const embac_flash_config_t* config,
                                 embac_flash_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_flash_deinit(embac_flash_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_flash_info(const embac_flash_t* driver,
                                embac_flash_info_t* info) {
	(void)driver;
	(void)info;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_flash_read(const embac_flash_t* driver, size_t offset,
                                void* out, size_t length) {
	(void)driver;
	(void)offset;
	(void)out;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_flash_write(embac_flash_t* driver, size_t offset,
                                 const void* data, size_t length) {
	(void)driver;
	(void)offset;
	(void)data;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_flash_erase(embac_flash_t* driver, size_t offset,
                                 size_t length) {
	(void)driver;
	(void)offset;
	(void)length;
	return EMBAC_ERROR_UNSUPPORTED;
}
