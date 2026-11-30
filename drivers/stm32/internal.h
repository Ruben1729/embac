#ifndef STMINI_STM32_INTERNAL_H
#define STMINI_STM32_INTERNAL_H
#include <limits.h>
#include <stmini/device.h>
#include <stmini/hal/comparator.h>
#include <stmini/hal/dac.h>
#include <stmini/hal/exti.h>
#include <stmini/hal/i2c.h>
#include <stmini/hal/time.h>
#include <stmini/hal/uart.h>

#include "chip.h"

typedef enum {
	ROUTE_TX,
	ROUTE_RX,
	ROUTE_RTS,
	ROUTE_CTS,
	ROUTE_SCL,
	ROUTE_SDA,
	ROUTE_POSITIVE,
	ROUTE_OUTPUT
} stmini_route_signal_t;
typedef struct {
	stmini_pin_t pin;
	uint8_t signal, af, selector;
} stmini_route_t;
struct stmini_uart_descriptor {
	USART_TypeDef* regs;
	volatile uint32_t* enable;
	uint32_t enable_mask, kernel_mask;
	const stmini_route_t* routes;
	size_t route_count;
	uint8_t id, irq, bus, tx_request, rx_request;
	bool low_power;
};
struct stmini_i2c_descriptor {
	I2C_TypeDef* regs;
	volatile uint32_t* enable;
	uint32_t enable_mask, kernel_mask;
	const stmini_route_t* routes;
	size_t route_count;
	uint8_t id, event_irq, error_irq;
};
struct stmini_dma_descriptor {
	DMA_Channel_TypeDef* regs;
	DMA_TypeDef* controller;
	DMAMUX_Channel_TypeDef* mux;
	uint8_t id, irq, shift;
	uint32_t enable_mask;
};
struct stmini_dac_descriptor {
	uintptr_t base;
	uint8_t id, channel;
};
struct stmini_comparator_descriptor {
	uintptr_t base;
	uint8_t id, dac_channel;
	const stmini_route_t* routes;
	size_t route_count;
};
struct stmini_rcc_descriptor {
	uint8_t device;
};
typedef struct {
	GPIO_TypeDef* regs;
	uint16_t mask, reserved;
} stmini_port_t;
extern const stmini_port_t stmini_ports[8];
extern const stmini_pin_t stmini_hse_pins[2];
extern stmini_uart_t* stmini_uart_owners[2];
extern stmini_i2c_t* stmini_i2c_owners[3];
extern stmini_dma_channel_t* stmini_dma_owners[16];
extern stmini_dac_channel_t* stmini_dac_owners[2];
extern stmini_comparator_t* stmini_comp_owners[2];
extern stmini_exti_input_t* stmini_exti_owners[16];
extern const stmini_uart_instance_t stmini_uarts[2];
extern const stmini_i2c_instance_t stmini_i2cs[3];
extern const stmini_dma_channel_instance_t stmini_dmas[16];
extern const stmini_dac_channel_instance_t stmini_dacs[2];
extern const stmini_comparator_instance_t stmini_comps[2];
extern stmini_clocks_t* stmini_active_clocks;
extern uint32_t stmini_clock_users;

uint32_t stmini_lock(void);
void stmini_unlock(uint32_t previous);
bool stmini_time_ready(void);
stmini_status_t stmini_timeout_valid(uint32_t timeout_ms);
bool stmini_expired(uint32_t start, uint32_t timeout_ms);
void stmini_poll(void);
stmini_status_t stmini_wait_bits(volatile uint32_t* reg, uint32_t mask,
                                 uint32_t value, uint32_t start,
                                 uint32_t timeout_ms);
void stmini_clear_flags(volatile uint32_t* clear, volatile uint32_t* status,
                        uint32_t mask);
stmini_status_t stmini_clock_acquire(const stmini_clocks_t* clocks);
void stmini_clock_release(const stmini_clocks_t* clocks);
bool stmini_clocks_valid(const stmini_clocks_t* clocks);
stmini_status_t stmini_pin_claim(stmini_pin_t pin, const void* owner,
                                 bool allow_reserved);
void stmini_pin_release(stmini_pin_t pin, const void* owner);
void stmini_pin_mode(stmini_pin_t pin, uint8_t mode, bool open_drain,
                     stmini_gpio_pull_t pull, stmini_gpio_speed_t speed,
                     uint8_t af);
void stmini_pin_write(stmini_pin_t pin, bool high);
bool stmini_pin_read(stmini_pin_t pin);
bool stmini_pin_owned(stmini_pin_t pin, const void* owner);
bool stmini_owner_used(const void* owner);
const stmini_route_t* stmini_find_route(const stmini_route_t* routes,
                                        size_t count, stmini_pin_t pin,
                                        uint8_t signal);
stmini_status_t stmini_irq_acquire(uint8_t irq, uint8_t priority);
void stmini_irq_release(uint8_t irq);
void stmini_dispatch_irq(uint8_t irq);
uint8_t stmini_exti_irq(unsigned line);
bool stmini_dma_valid(const stmini_dma_channel_t* channel);
stmini_status_t stmini_dma_bind(stmini_dma_channel_t* channel, void* owner,
                                uint8_t request);
void stmini_dma_unbind(stmini_dma_channel_t* channel, void* owner);
stmini_status_t stmini_dma_start(stmini_dma_channel_t* channel, bool tx,
                                 volatile uint32_t* peripheral, void* memory,
                                 size_t length,
                                 void (*notify)(void*, stmini_status_t),
                                 void* user);
stmini_status_t stmini_dma_stop(stmini_dma_channel_t* channel, uint32_t start,
                                uint32_t timeout_ms);
size_t stmini_dma_progress(const stmini_dma_channel_t* channel);
bool stmini_device_dma_memory(const void* memory, size_t length);
#endif
