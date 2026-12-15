/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_EXTI_H
#define EMBAC_HAL_EXTI_H

#include "gpio.h"
typedef enum {
	EMBAC_EXTI_RISING_EDGE = 1,
	EMBAC_EXTI_FALLING_EDGE = 2,
	EMBAC_EXTI_BOTH_EDGES = 3
} embac_exti_edge_t;
typedef struct {
	embac_pin_t pin;
	embac_gpio_pull_t pull;
	embac_exti_edge_t edge;
	uint8_t interrupt_priority;
} embac_exti_input_config_t;
typedef struct {
	const void* _self;
	const embac_clocks_t* _clocks;
	embac_pin_t _pin;
	volatile uint32_t _events;
	uint8_t _edge, _channel;
} embac_exti_input_t;
static inline embac_exti_input_config_t embac_exti_input_config(
    embac_pin_t pin) {
	return (embac_exti_input_config_t){
	    .pin = pin, .edge = EMBAC_EXTI_FALLING_EDGE, .interrupt_priority = 4u};
}
static inline void embac_exti_input_with_pull(
    embac_exti_input_config_t* config, embac_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void embac_exti_input_with_edge(
    embac_exti_input_config_t* config, embac_exti_edge_t value) {
	if (config != NULL)
		config->edge = value;
}
static inline void embac_exti_input_with_interrupt_priority(
    embac_exti_input_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}

embac_status_t embac_exti_input_build(
    const embac_exti_input_config_t* config, embac_exti_input_t* driver);
embac_status_t embac_exti_input_deinit(embac_exti_input_t* driver);
embac_status_t embac_exti_input_read(const embac_exti_input_t* driver,
                                       embac_gpio_level_t* level);
embac_status_t embac_exti_input_wait_for_level(embac_exti_input_t* driver,
                                                 embac_gpio_level_t level,
                                                 uint32_t timeout_ms);
void embac_exti_on_irq(void);

#endif
