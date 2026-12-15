/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_UART_H
#define EMBAC_HAL_UART_H

#include "dma.h"
#include "gpio.h"
typedef enum {
	EMBAC_UART_MODE_BLOCKING,
	EMBAC_UART_MODE_INTERRUPT,
	EMBAC_UART_MODE_DMA
} embac_uart_mode_t;
typedef enum {
	EMBAC_UART_DATA_BITS_7 = 7,
	EMBAC_UART_DATA_BITS_8 = 8
} embac_uart_data_bits_t;
typedef enum {
	EMBAC_UART_PARITY_NONE,
	EMBAC_UART_PARITY_EVEN,
	EMBAC_UART_PARITY_ODD
} embac_uart_parity_t;
typedef enum {
	EMBAC_UART_STOP_BITS_1,
	EMBAC_UART_STOP_BITS_0_5,
	EMBAC_UART_STOP_BITS_2,
	EMBAC_UART_STOP_BITS_1_5
} embac_uart_stop_bits_t;
typedef enum {
	EMBAC_UART_FLOW_CONTROL_NONE,
	EMBAC_UART_FLOW_CONTROL_RTS,
	EMBAC_UART_FLOW_CONTROL_CTS,
	EMBAC_UART_FLOW_CONTROL_RTS_CTS
} embac_uart_flow_control_t;
typedef void (*embac_uart_completion_fn)(void* user, embac_status_t status,
                                          size_t transferred);
typedef struct {
	embac_uart_instance_t instance;
	const embac_clocks_t* clocks;
	embac_pin_t tx_pin, rx_pin, rts_pin, cts_pin;
	uint32_t baudrate, initialization_timeout_ms;
	embac_uart_data_bits_t data_bits;
	embac_uart_parity_t parity;
	embac_uart_stop_bits_t stop_bits;
	embac_uart_flow_control_t flow_control;
	embac_uart_mode_t mode;
	uint8_t interrupt_priority;
	embac_dma_channel_t *tx_dma, *rx_dma;
} embac_uart_config_t;
typedef struct {
	const void* _self;
	embac_uart_instance_t _instance;
	const embac_clocks_t* _clocks;
	embac_pin_t _pins[4];
	uint8_t _pin_count, _mode, _mask;
	embac_dma_channel_t *_tx_dma, *_rx_dma;
	const uint8_t* _tx_data;
	uint8_t* _rx_data;
	size_t _tx_length, _rx_length, _tx_position, _rx_position;
	embac_uart_completion_fn _tx_complete, _rx_complete;
	void *_tx_user, *_rx_user;
	volatile bool _tx_active, _rx_active;
	volatile uint8_t _callback_depth;
	bool _aborting;
} embac_uart_t;
static inline embac_uart_config_t embac_uart_config(
    embac_uart_instance_t instance) {
	return (embac_uart_config_t){.instance = instance,
	                              .tx_pin = EMBAC_PIN_NONE,
	                              .rx_pin = EMBAC_PIN_NONE,
	                              .rts_pin = EMBAC_PIN_NONE,
	                              .cts_pin = EMBAC_PIN_NONE,
	                              .baudrate = 115200u,
	                              .initialization_timeout_ms = 100u,
	                              .data_bits = EMBAC_UART_DATA_BITS_8,
	                              .parity = EMBAC_UART_PARITY_NONE,
	                              .stop_bits = EMBAC_UART_STOP_BITS_1,
	                              .flow_control = EMBAC_UART_FLOW_CONTROL_NONE,
	                              .mode = EMBAC_UART_MODE_BLOCKING,
	                             .interrupt_priority = 4u};
}
static inline void embac_uart_with_clocks(embac_uart_config_t* config,
                                           const embac_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void embac_uart_with_tx_pin(embac_uart_config_t* config,
                                           embac_pin_t value) {
	if (config != NULL)
		config->tx_pin = value;
}
static inline void embac_uart_with_rx_pin(embac_uart_config_t* config,
                                           embac_pin_t value) {
	if (config != NULL)
		config->rx_pin = value;
}
static inline void embac_uart_with_rts_pin(embac_uart_config_t* config,
                                            embac_pin_t value) {
	if (config != NULL)
		config->rts_pin = value;
}
static inline void embac_uart_with_cts_pin(embac_uart_config_t* config,
                                            embac_pin_t value) {
	if (config != NULL)
		config->cts_pin = value;
}
static inline void embac_uart_with_baudrate(embac_uart_config_t* config,
                                             uint32_t value) {
	if (config != NULL)
		config->baudrate = value;
}
static inline void embac_uart_with_initialization_timeout_ms(
    embac_uart_config_t* config, uint32_t value) {
	if (config != NULL)
		config->initialization_timeout_ms = value;
}
static inline void embac_uart_with_data_bits(embac_uart_config_t* config,
                                              embac_uart_data_bits_t value) {
	if (config != NULL)
		config->data_bits = value;
}
static inline void embac_uart_with_parity(embac_uart_config_t* config,
                                           embac_uart_parity_t value) {
	if (config != NULL)
		config->parity = value;
}
static inline void embac_uart_with_stop_bits(embac_uart_config_t* config,
                                              embac_uart_stop_bits_t value) {
	if (config != NULL)
		config->stop_bits = value;
}
static inline void embac_uart_with_flow_control(
    embac_uart_config_t* config, embac_uart_flow_control_t value) {
	if (config != NULL)
		config->flow_control = value;
}
static inline void embac_uart_with_mode(embac_uart_config_t* config,
                                         embac_uart_mode_t value) {
	if (config != NULL)
		config->mode = value;
}
static inline void embac_uart_with_interrupt_priority(
    embac_uart_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}
static inline void embac_uart_with_tx_dma(embac_uart_config_t* config,
                                           embac_dma_channel_t* value) {
	if (config != NULL)
		config->tx_dma = value;
}
static inline void embac_uart_with_rx_dma(embac_uart_config_t* config,
                                           embac_dma_channel_t* value) {
	if (config != NULL)
		config->rx_dma = value;
}

embac_status_t embac_uart_build(const embac_uart_config_t* config,
                                  embac_uart_t* uart);
embac_status_t embac_uart_deinit(embac_uart_t* uart);
embac_status_t embac_uart_write_blocking(embac_uart_t* uart,
                                           const uint8_t* data, size_t length,
                                           size_t* written,
                                           uint32_t timeout_ms);
embac_status_t embac_uart_read_blocking(embac_uart_t* uart, uint8_t* data,
                                          size_t length, size_t* received,
                                          uint32_t timeout_ms);
/* Accepted starts borrow data/user until one terminal callback; rejected starts
 * borrow nothing. Callback runs in ISR, or abort's caller for cancellation.
 * Callbacks must not reenter UART operations, block, or destroy dependencies.
 */
embac_status_t embac_uart_write_async(embac_uart_t* uart,
                                        const uint8_t* data, size_t length,
                                        embac_uart_completion_fn complete,
                                        void* user);
embac_status_t embac_uart_read_async(embac_uart_t* uart, uint8_t* data,
                                       size_t length,
                                       embac_uart_completion_fn complete,
                                       void* user);
/* Success quiesces both directions and all their callbacks. Failure retains
 * ownership; buffers/dependencies must remain alive until recovery succeeds. */
embac_status_t embac_uart_abort(embac_uart_t* uart, uint32_t timeout_ms);
void embac_uart_on_irq(embac_uart_t* uart);

#endif
