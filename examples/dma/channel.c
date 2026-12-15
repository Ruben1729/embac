/* C11 peripheral example; compile against the selected embac device. */
#include "channel.h"

embac_status_t example_dma_channel_open(embac_dma_channel_instance_t instance,
                                         embac_dma_priority_t priority,
                                         uint8_t interrupt_priority,
                                         embac_dma_channel_t* channel) {
	embac_dma_channel_config_t config = embac_dma_channel_config(instance);
	embac_dma_channel_with_priority(&config, priority);
	embac_dma_channel_with_interrupt_priority(&config, interrupt_priority);
	return embac_dma_channel_build(&config, channel);
}
