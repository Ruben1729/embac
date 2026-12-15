#include "internal.h"

/* nRF54LM20A uses peripheral-integrated EasyDMA (no standalone DMA channel
 * handles) and does not implement the STM32G4 internal DAC3/COMP1-2 path. */
embac_status_t embac_dma_channel_build(
    const embac_dma_channel_config_t* config, embac_dma_channel_t* channel) {
	(void)config;
	(void)channel;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_dma_channel_deinit(embac_dma_channel_t* channel) {
	(void)channel;
	return EMBAC_ERROR_UNSUPPORTED;
}
void embac_dma_channel_on_irq(embac_dma_channel_t* channel) { (void)channel; }

embac_status_t embac_dac_channel_build(
    const embac_dac_channel_config_t* config, embac_dac_channel_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_dac_channel_deinit(embac_dac_channel_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_dac_channel_write_raw(embac_dac_channel_t* driver,
                                           uint16_t code, uint32_t timeout_ms) {
	(void)driver;
	(void)code;
	(void)timeout_ms;
	return EMBAC_ERROR_UNSUPPORTED;
}

embac_status_t embac_comparator_build(const embac_comparator_config_t* config,
                                      embac_comparator_t* driver) {
	(void)config;
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_deinit(embac_comparator_t* driver) {
	(void)driver;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_read(const embac_comparator_t* driver,
                                     embac_comparator_level_t* level) {
	(void)driver;
	(void)level;
	return EMBAC_ERROR_UNSUPPORTED;
}
embac_status_t embac_comparator_set_options(
    embac_comparator_t* driver, embac_comparator_hysteresis_t hysteresis,
    embac_comparator_polarity_t polarity) {
	(void)driver;
	(void)hysteresis;
	(void)polarity;
	return EMBAC_ERROR_UNSUPPORTED;
}
