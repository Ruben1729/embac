#ifndef EMBAC_NRF_INTERNAL_H
#define EMBAC_NRF_INTERNAL_H
#include <embac/device.h>
#include <embac/hal/adc.h>
#include <embac/hal/comparator.h>
#include <embac/hal/dac.h>
#include <embac/hal/exti.h>
#include <embac/hal/flash.h>
#include <embac/hal/i2c.h>
#include <embac/hal/pwm.h>
#include <embac/hal/spi.h>
#include <embac/hal/time.h>
#include <embac/hal/uart.h>
#include <embac/hal/wdt.h>
#include <limits.h>

#include "chip.h"
#ifndef EMBAC_HOST_TEST
#include <cmsis_compiler.h>
#endif

#define EMBAC_NRF_PORT_COUNT 4u
#define EMBAC_NRF_UART_COUNT 5u
#define EMBAC_NRF_I2C_COUNT 4u
#define EMBAC_NRF_SPI_COUNT 5u
#define EMBAC_NRF_PWM_COUNT 2u
#define EMBAC_NRF_SLOT_COUNT 5u
#define EMBAC_NRF_GPIOTE_CHANNELS 8u
#define EMBAC_NRF_IRQ_MAX 320u
#define EMBAC_NRF_PSEL_DISCONNECTED 0xFFFFFFFFUL
#ifdef NRF_TRUSTZONE_NONSECURE
#define EMBAC_NRF_GPIOTE20_IRQn GPIOTE20_0_IRQn
#else
#define EMBAC_NRF_GPIOTE20_IRQn GPIOTE20_1_IRQn
#endif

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
	NRF_TWIM_Type* twim;
	NRF_TWIS_Type* twis;
	uint8_t id, slot;
	uint16_t irq;
	uint8_t port_mask;
};
struct embac_spi_descriptor {
	NRF_SPIM_Type* regs;
	uint8_t id, slot;
	uint16_t irq;
	uint8_t port_mask;
	uint32_t core_hz;
	uint8_t min_divisor;
};
struct embac_pwm_descriptor {
	NRF_PWM_Type* regs;
	uint8_t id;
	uint8_t port_mask;
};
struct embac_adc_descriptor {
	NRF_SAADC_Type* regs;
	uint8_t id;
};
struct embac_wdt_descriptor {
	NRF_WDT_Type* regs;
	uint8_t id;
};
struct embac_flash_descriptor {
	NRF_RRAMC_Type* regs;
	uintptr_t base;
	size_t size, erase_block_size, write_granularity;
};
typedef struct {
	NRF_GPIO_Type* regs;
	uint32_t mask, reserved;
} embac_nrf_port_t;

static inline uint32_t embac_nrf_pin_cnf(uint32_t dir, uint32_t input,
                                         uint32_t pull, uint32_t drive0,
                                         uint32_t drive1) {
	return ((dir << GPIO_PIN_CNF_DIR_Pos) & GPIO_PIN_CNF_DIR_Msk) |
	       ((input << GPIO_PIN_CNF_INPUT_Pos) & GPIO_PIN_CNF_INPUT_Msk) |
	       ((pull << GPIO_PIN_CNF_PULL_Pos) & GPIO_PIN_CNF_PULL_Msk) |
	       ((drive0 << GPIO_PIN_CNF_DRIVE0_Pos) & GPIO_PIN_CNF_DRIVE0_Msk) |
	       ((drive1 << GPIO_PIN_CNF_DRIVE1_Pos) & GPIO_PIN_CNF_DRIVE1_Msk);
}

extern const embac_nrf_port_t embac_nrf_ports[EMBAC_NRF_PORT_COUNT];
extern const embac_pin_t embac_nrf_lfxo_pins[2];
extern const embac_uart_instance_t embac_nrf_uarts[EMBAC_NRF_UART_COUNT];
extern const embac_i2c_instance_t embac_nrf_i2cs[EMBAC_NRF_I2C_COUNT];
extern const embac_spi_instance_t embac_nrf_spis[EMBAC_NRF_SPI_COUNT];
extern const embac_pwm_instance_t embac_nrf_pwms[EMBAC_NRF_PWM_COUNT];

extern embac_uart_t* embac_nrf_uart_owners[EMBAC_NRF_UART_COUNT];
extern embac_i2c_t* embac_nrf_i2c_owners[EMBAC_NRF_I2C_COUNT];
extern embac_spi_controller_t* embac_nrf_spi_owners[EMBAC_NRF_SPI_COUNT];
extern embac_pwm_t* embac_nrf_pwm_owners[EMBAC_NRF_PWM_COUNT];
extern embac_adc_t* embac_nrf_adc_owner;
extern embac_wdt_t* embac_nrf_wdt_owner;
extern embac_flash_t* embac_nrf_flash_owner;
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
