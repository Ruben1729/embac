/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_EXTI_H
#define STMINI_HAL_EXTI_H

#include "gpio.h"
typedef enum {
	STMINI_EXTI_RISING_EDGE = 1,
	STMINI_EXTI_FALLING_EDGE = 2,
	STMINI_EXTI_BOTH_EDGES = 3
} stmini_exti_edge_t;
typedef struct {
	stmini_pin_t pin;
	stmini_gpio_pull_t pull;
	stmini_exti_edge_t edge;
	uint8_t interrupt_priority;
} stmini_exti_input_config_t;
typedef struct {
	const void* _self;
	const stmini_clocks_t* _clocks;
	stmini_pin_t _pin;
	volatile uint32_t _events;
	uint8_t _edge;
} stmini_exti_input_t;
static inline stmini_exti_input_config_t stmini_exti_input_config(
    stmini_pin_t pin) {
	return (stmini_exti_input_config_t){
	    .pin = pin, .edge = STMINI_EXTI_FALLING_EDGE, .interrupt_priority = 8u};
}
static inline void stmini_exti_input_with_pull(
    stmini_exti_input_config_t* config, stmini_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void stmini_exti_input_with_edge(
    stmini_exti_input_config_t* config, stmini_exti_edge_t value) {
	if (config != NULL)
		config->edge = value;
}
static inline void stmini_exti_input_with_interrupt_priority(
    stmini_exti_input_config_t* config, uint8_t value) {
	if (config != NULL)
		config->interrupt_priority = value;
}

stmini_status_t stmini_exti_input_build(
    const stmini_exti_input_config_t* config, stmini_exti_input_t* driver);
stmini_status_t stmini_exti_input_deinit(stmini_exti_input_t* driver);
stmini_status_t stmini_exti_input_read(const stmini_exti_input_t* driver,
                                       stmini_gpio_level_t* level);
stmini_status_t stmini_exti_input_wait_for_level(stmini_exti_input_t* driver,
                                                 stmini_gpio_level_t level,
                                                 uint32_t timeout_ms);
void stmini_exti_on_irq(void);

#endif
