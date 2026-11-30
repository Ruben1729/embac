/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_UART_H
#define STMINI_HAL_UART_H

#include "dma.h"
#include "gpio.h"
typedef enum {
	STMINI_UART_MODE_BLOCKING,
	STMINI_UART_MODE_INTERRUPT,
	STMINI_UART_MODE_DMA
} stmini_uart_mode_t;
typedef enum {
	STMINI_UART_DATA_BITS_7 = 7,
	STMINI_UART_DATA_BITS_8 = 8
} stmini_uart_data_bits_t;
typedef enum {
	STMINI_UART_PARITY_NONE,
	STMINI_UART_PARITY_EVEN,
	STMINI_UART_PARITY_ODD
} stmini_uart_parity_t;
typedef enum {
	STMINI_UART_STOP_BITS_1,
	STMINI_UART_STOP_BITS_0_5,
	STMINI_UART_STOP_BITS_2,
	STMINI_UART_STOP_BITS_1_5
} stmini_uart_stop_bits_t;
typedef enum {
	STMINI_UART_FLOW_CONTROL_NONE,
	STMINI_UART_FLOW_CONTROL_RTS,
	STMINI_UART_FLOW_CONTROL_CTS,
	STMINI_UART_FLOW_CONTROL_RTS_CTS
} stmini_uart_flow_control_t;
typedef void (*stmini_uart_completion_fn)(void* user, stmini_status_t status,
                                          size_t transferred);
typedef struct {
	stmini_uart_instance_t instance;
	const stmini_clocks_t* clocks;
	stmini_pin_t tx_pin, rx_pin, rts_pin, cts_pin;
	uint32_t baudrate, initialization_timeout_ms;
	stmini_uart_data_bits_t data_bits;
	stmini_uart_parity_t parity;
	stmini_uart_stop_bits_t stop_bits;
	stmini_uart_flow_control_t flow_control;
	stmini_uart_mode_t mode;
	uint8_t interrupt_priority;
	stmini_dma_channel_t *tx_dma, *rx_dma;
} stmini_uart_config_t;
typedef struct {
	const void* _self;
	stmini_uart_instance_t _instance;
	const stmini_clocks_t* _clocks;
	stmini_pin_t _pins[4];
	uint8_t _pin_count, _mode, _mask;
	stmini_dma_channel_t *_tx_dma, *_rx_dma;
	const uint8_t* _tx_data;
	uint8_t* _rx_data;
	size_t _tx_length, _rx_length, _tx_position, _rx_position;
	stmini_uart_completion_fn _tx_complete, _rx_complete;
	void *_tx_user, *_rx_user;
	volatile bool _tx_active, _rx_active;
	volatile uint8_t _callback_depth;
	bool _aborting;
} stmini_uart_t;
static inline stmini_uart_config_t stmini_uart_config(
    stmini_uart_instance_t instance) {
	return (stmini_uart_config_t){.instance = instance,
	                              .tx_pin = STMINI_PIN_NONE,
	                              .rx_pin = STMINI_PIN_NONE,
	                              .rts_pin = STMINI_PIN_NONE,
	                              .cts_pin = STMINI_PIN_NONE,
	                              .baudrate = 115200u,
	                              .initialization_timeout_ms = 100u,
	                              .data_bits = STMINI_UART_DATA_BITS_8,
	                              .parity = STMINI_UART_PARITY_NONE,
	                              .stop_bits = STMINI_UART_STOP_BITS_1,
	                              .flow_control = STMINI_UART_FLOW_CONTROL_NONE,
	                              .mode = STMINI_UART_MODE_BLOCKING,
	                              .interrupt_priority = 8u};
}
static inline void stmini_uart_with_clocks(stmini_uart_config_t* config,
                                           const stmini_clocks_t* value) {
	if (config != NULL)
		config->clocks = value;
}
static inline void stmini_uart_with_tx_pin(stmini_uart_config_t* config,
                                           stmini_pin_t value) {
	if (config != NULL)
		config->tx_pin = value;
}
static inline void stmini_uart_with_rx_pin(stmini_uart_config_t* config,
                                           stmini_pin_t value) {
	if (config != NULL)
		config->rx_pin = value;
}
static inline void stmini_uart_with_rts_pin(stmini_uart_config_t* config,
                                            stmini_pin_t value) {
	if (config != NULL)
		config->rts_pin = value;
}
static inline void stmini_uart_with_cts_pin(stmini_uart_config_t* config,
                                            stmini_pin_t value) {
	if (config != NULL)
		config->cts_pin = value;
}
static inline void stmini_uart_with_baudrate(stmini_uart_config_t* config,
                                             uint32_t value) {
	if (config != NULL)
		config->baudrate = value;
}
static inline void stmini_uart_with_initialization_timeout_ms(
    stmini_uart_config_t* config, uint32_t value) {
	if (config != NULL)
		config->initialization_timeout_ms = value;
}
static inline void stmini_uart_with_data_bits(stmini_uart_config_t* config,
                                              stmini_uart_data_bits_t value) {
	if (config != NULL)
		config->data_bits = value;
}
static inline void stmini_uart_with_parity(stmini_uart_config_t* config,
                                           stmini_uart_parity_t value) {
	if (config != NULL)
		config->parity = value;
}
static inline void stmini_uart_with_stop_bits(stmini_uart_config_t* config,
                                              stmini_uart_stop_bits_t value) {
	if (config != NULL)
		config->stop_bits = value;
}
static inline void stmini_uart_with_flow_control(
    stmini_uart_config_t* config, stmini_uart_flow_control_t value) {
	if (config != NULL)
		config->flow_control = value;
}
static inline void stmini_uart_with_mode(stmini_uart_config_t* config,
                                         stmini_uart_mode_t value) {
	if (config != NULL)
		config->mode = value;
}
static inline void stmini_uart_with_interrupt_priority(
    stmini_uart_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}
static inline void stmini_uart_with_tx_dma(stmini_uart_config_t* config,
                                           stmini_dma_channel_t* value) {
	if (config != NULL)
		config->tx_dma = value;
}
static inline void stmini_uart_with_rx_dma(stmini_uart_config_t* config,
                                           stmini_dma_channel_t* value) {
	if (config != NULL)
		config->rx_dma = value;
}

stmini_status_t stmini_uart_build(const stmini_uart_config_t* config,
                                  stmini_uart_t* uart);
stmini_status_t stmini_uart_deinit(stmini_uart_t* uart);
stmini_status_t stmini_uart_write_blocking(stmini_uart_t* uart,
                                           const uint8_t* data, size_t length,
                                           size_t* written,
                                           uint32_t timeout_ms);
stmini_status_t stmini_uart_read_blocking(stmini_uart_t* uart, uint8_t* data,
                                          size_t length, size_t* received,
                                          uint32_t timeout_ms);
/* Accepted starts borrow data/user until one terminal callback; rejected starts
 * borrow nothing. Callback runs in ISR, or abort's caller for cancellation.
 * Callbacks must not reenter UART operations, block, or destroy dependencies.
 */
stmini_status_t stmini_uart_write_async(stmini_uart_t* uart,
                                        const uint8_t* data, size_t length,
                                        stmini_uart_completion_fn complete,
                                        void* user);
stmini_status_t stmini_uart_read_async(stmini_uart_t* uart, uint8_t* data,
                                       size_t length,
                                       stmini_uart_completion_fn complete,
                                       void* user);
/* Success quiesces both directions and all their callbacks. Failure retains
 * ownership; buffers/dependencies must remain alive until recovery succeeds. */
stmini_status_t stmini_uart_abort(stmini_uart_t* uart, uint32_t timeout_ms);
void stmini_uart_on_irq(stmini_uart_t* uart);

#endif
