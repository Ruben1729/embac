/* C11 peripheral example; compile against the selected stmini device. */
#include "channel.h"

stmini_status_t example_dma_channel_open(stmini_dma_channel_instance_t instance,
                                         stmini_dma_priority_t priority,
                                         uint8_t interrupt_priority,
                                         stmini_dma_channel_t* channel) {
	stmini_dma_channel_config_t config = stmini_dma_channel_config(instance);
	stmini_dma_channel_with_priority(&config, priority);
	stmini_dma_channel_with_interrupt_priority(&config, interrupt_priority);
	return stmini_dma_channel_build(&config, channel);
}
