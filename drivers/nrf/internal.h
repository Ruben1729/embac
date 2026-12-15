#ifndef EMBAC_NRF_INTERNAL_H
#define EMBAC_NRF_INTERNAL_H
#include <embac/device.h>
#include <embac/hal/comparator.h>
#include <embac/hal/dac.h>
#include <embac/hal/exti.h>
#include <embac/hal/i2c.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <limits.h>

#include "nrf54lm20a_regs.h"
#ifdef EMBAC_HOST_TEST
#include "fake_nrf_registers.h"
#else
#include <cmsis_compiler.h>
#endif

#define EMBAC_NRF_PORT_COUNT 4u
#define EMBAC_NRF_UART_COUNT 5u
#define EMBAC_NRF_I2C_COUNT 4u
#define EMBAC_NRF_SLOT_COUNT 5u
#define EMBAC_NRF_GPIOTE_CHANNELS 8u
#define EMBAC_NRF_IRQ_MAX 320u

struct embac_clocks_descriptor {
	uint8_t device;
};
struct embac_uart_descriptor {
	NRF_UARTE_Type* regs;
	uint8_t id, slot;
	uint16_t irq;
	uint8_t port_mask;
};
struct embac_i2c_descriptor {
	NRF_TWI_Type* regs;
	uint8_t id, slot;
	uint16_t irq;
	uint8_t port_mask;
};
typedef struct {
	NRF_GPIO_Type* regs;
	uint32_t mask, reserved;
} embac_nrf_port_t;

extern const embac_nrf_port_t embac_nrf_ports[EMBAC_NRF_PORT_COUNT];
extern const embac_pin_t embac_nrf_lfxo_pins[2];
extern const embac_uart_instance_t embac_nrf_uarts[EMBAC_NRF_UART_COUNT];
extern const embac_i2c_instance_t embac_nrf_i2cs[EMBAC_NRF_I2C_COUNT];

extern embac_uart_t* embac_nrf_uart_owners[EMBAC_NRF_UART_COUNT];
extern embac_i2c_t* embac_nrf_i2c_owners[EMBAC_NRF_I2C_COUNT];
extern const void* embac_nrf_slot_owners[EMBAC_NRF_SLOT_COUNT];
extern embac_exti_input_t* embac_nrf_exti_owners[EMBAC_NRF_GPIOTE_CHANNELS];
extern embac_clocks_t* embac_nrf_active_clocks;
extern uint32_t embac_nrf_clock_users;

uint32_t embac_nrf_lock(void);
void embac_nrf_unlock(uint32_t previous);
bool embac_nrf_time_ready(void);
embac_status_t embac_nrf_timeout_valid(uint32_t timeout_ms);
bool embac_nrf_expired(uint32_t start, uint32_t timeout_ms);
void embac_nrf_poll(void);
embac_status_t embac_nrf_wait_nonzero(volatile uint32_t* reg, uint32_t start,
                                      uint32_t timeout_ms);
bool embac_nrf_clocks_valid(const embac_clocks_t* clocks);
embac_status_t embac_nrf_clock_acquire(const embac_clocks_t* clocks);
void embac_nrf_clock_release(const embac_clocks_t* clocks);
embac_status_t embac_nrf_pin_claim(embac_pin_t pin, const void* owner,
                                   bool allow_reserved);
void embac_nrf_pin_release(embac_pin_t pin, const void* owner);
bool embac_nrf_pin_owned(embac_pin_t pin, const void* owner);
void embac_nrf_pin_config(embac_pin_t pin, uint32_t cnf);
void embac_nrf_pin_write(embac_pin_t pin, bool high);
bool embac_nrf_pin_read(embac_pin_t pin);
uint32_t embac_nrf_pin_psel(embac_pin_t pin);
bool embac_nrf_owner_used(const void* owner);
embac_status_t embac_nrf_slot_claim(uint8_t slot, const void* owner);
void embac_nrf_slot_release(uint8_t slot, const void* owner);
embac_status_t embac_nrf_irq_acquire(uint16_t irq, uint8_t priority);
void embac_nrf_irq_release(uint16_t irq);
void embac_nrf_dispatch_irq(uint16_t irq);
bool embac_device_dma_memory(const void* memory, size_t length);

#endif
