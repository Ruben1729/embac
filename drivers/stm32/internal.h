#ifndef EMBAC_STM32_INTERNAL_H
#define EMBAC_STM32_INTERNAL_H
#include <limits.h>
#include <embac/device.h>
#include <embac/hal/comparator.h>
#include <embac/hal/dac.h>
#include <embac/hal/exti.h>
#include <embac/hal/i2c.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>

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
} embac_route_signal_t;
typedef struct {
	embac_pin_t pin;
	uint8_t signal, af, selector;
} embac_route_t;
struct embac_uart_descriptor {
	USART_TypeDef* regs;
	volatile uint32_t* enable;
	uint32_t enable_mask, kernel_mask;
	const embac_route_t* routes;
	size_t route_count;
	uint8_t id, irq, bus, tx_request, rx_request;
	bool low_power;
};
struct embac_i2c_descriptor {
	I2C_TypeDef* regs;
	volatile uint32_t* enable;
	uint32_t enable_mask, kernel_mask;
	const embac_route_t* routes;
	size_t route_count;
	uint8_t id, event_irq, error_irq;
};
struct embac_dma_descriptor {
	DMA_Channel_TypeDef* regs;
	DMA_TypeDef* controller;
	DMAMUX_Channel_TypeDef* mux;
	uint8_t id, irq, shift;
	uint32_t enable_mask;
};
struct embac_dac_descriptor {
	uintptr_t base;
	uint8_t id, channel;
};
struct embac_comparator_descriptor {
	uintptr_t base;
	uint8_t id, dac_channel;
	const embac_route_t* routes;
	size_t route_count;
};
struct embac_clocks_descriptor {
	uint8_t device;
};
typedef struct {
	GPIO_TypeDef* regs;
	uint16_t mask, reserved;
} embac_port_t;
extern const embac_port_t embac_ports[8];
extern const embac_pin_t embac_hse_pins[2];
extern embac_uart_t* embac_uart_owners[2];
extern embac_i2c_t* embac_i2c_owners[3];
extern embac_dma_channel_t* embac_dma_owners[16];
extern embac_dac_channel_t* embac_dac_owners[2];
extern embac_comparator_t* embac_comp_owners[2];
extern embac_exti_input_t* embac_exti_owners[16];
extern const embac_uart_instance_t embac_uarts[2];
extern const embac_i2c_instance_t embac_i2cs[3];
extern const embac_dma_channel_instance_t embac_dmas[16];
extern const embac_dac_channel_instance_t embac_dacs[2];
extern const embac_comparator_instance_t embac_comps[2];
extern embac_clocks_t* embac_active_clocks;
extern uint32_t embac_clock_users;

uint32_t embac_lock(void);
void embac_unlock(uint32_t previous);
bool embac_time_ready(void);
embac_status_t embac_timeout_valid(uint32_t timeout_ms);
bool embac_expired(uint32_t start, uint32_t timeout_ms);
void embac_poll(void);
embac_status_t embac_wait_bits(volatile uint32_t* reg, uint32_t mask,
                                 uint32_t value, uint32_t start,
                                 uint32_t timeout_ms);
void embac_clear_flags(volatile uint32_t* clear, volatile uint32_t* status,
                        uint32_t mask);
embac_status_t embac_clock_acquire(const embac_clocks_t* clocks);
void embac_clock_release(const embac_clocks_t* clocks);
bool embac_clocks_valid(const embac_clocks_t* clocks);
embac_status_t embac_pin_claim(embac_pin_t pin, const void* owner,
                                 bool allow_reserved);
void embac_pin_release(embac_pin_t pin, const void* owner);
void embac_pin_mode(embac_pin_t pin, uint8_t mode, bool open_drain,
                     embac_gpio_pull_t pull, embac_gpio_speed_t speed,
                     uint8_t af);
void embac_pin_write(embac_pin_t pin, bool high);
bool embac_pin_read(embac_pin_t pin);
bool embac_pin_owned(embac_pin_t pin, const void* owner);
bool embac_owner_used(const void* owner);
const embac_route_t* embac_find_route(const embac_route_t* routes,
                                        size_t count, embac_pin_t pin,
                                        uint8_t signal);
embac_status_t embac_irq_acquire(uint8_t irq, uint8_t priority);
void embac_irq_release(uint8_t irq);
void embac_dispatch_irq(uint8_t irq);
uint8_t embac_exti_irq(unsigned line);
bool embac_dma_valid(const embac_dma_channel_t* channel);
embac_status_t embac_dma_bind(embac_dma_channel_t* channel, void* owner,
                                uint8_t request);
void embac_dma_unbind(embac_dma_channel_t* channel, void* owner);
embac_status_t embac_dma_start(embac_dma_channel_t* channel, bool tx,
                                 volatile uint32_t* peripheral, void* memory,
                                 size_t length,
                                 void (*notify)(void*, embac_status_t),
                                 void* user);
embac_status_t embac_dma_stop(embac_dma_channel_t* channel, uint32_t start,
                                uint32_t timeout_ms);
size_t embac_dma_progress(const embac_dma_channel_t* channel);
bool embac_device_dma_memory(const void* memory, size_t length);
#endif
