/* stmini: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef STMINI_HAL_GPIO_H
#define STMINI_HAL_GPIO_H

#include "clocks.h"
typedef enum { STMINI_GPIO_LOW, STMINI_GPIO_HIGH } stmini_gpio_level_t;
typedef enum {
	STMINI_GPIO_PULL_NONE,
	STMINI_GPIO_PULL_UP,
	STMINI_GPIO_PULL_DOWN
} stmini_gpio_pull_t;
typedef enum {
	STMINI_GPIO_SPEED_LOW,
	STMINI_GPIO_SPEED_MEDIUM,
	STMINI_GPIO_SPEED_HIGH,
	STMINI_GPIO_SPEED_VERY_HIGH
} stmini_gpio_speed_t;
typedef enum {
	STMINI_GPIO_DRIVEN_LOW,
	STMINI_GPIO_RELEASED
} stmini_gpio_drive_state_t;
typedef struct {
	stmini_pin_t pin;
	stmini_gpio_pull_t pull;
	stmini_gpio_speed_t speed;
	stmini_gpio_level_t initial_level;
	stmini_gpio_drive_state_t initial_state;
	uint8_t _mode;
} stmini_gpio_config_t;
typedef struct {
	const void* _self;
	const stmini_clocks_t* _clocks;
	stmini_pin_t _pin;
	uint8_t _mode;
} stmini_gpio_t;
typedef stmini_gpio_config_t stmini_gpio_input_config_t;
typedef stmini_gpio_t stmini_gpio_input_t;
static inline stmini_gpio_input_config_t stmini_gpio_input_config(
    stmini_pin_t pin) {
	return (stmini_gpio_input_config_t){.pin = pin,
	                                    .pull = STMINI_GPIO_PULL_NONE,
	                                    .speed = STMINI_GPIO_SPEED_LOW,
	                                    .initial_level = STMINI_GPIO_LOW,
	                                    .initial_state = STMINI_GPIO_RELEASED,
	                                    ._mode = 0u};
}
static inline void stmini_gpio_input_with_pull(
    stmini_gpio_input_config_t* config, stmini_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
stmini_status_t stmini_gpio_input_build(
    const stmini_gpio_input_config_t* config, stmini_gpio_input_t* driver);
stmini_status_t stmini_gpio_input_deinit(stmini_gpio_input_t* driver);
typedef stmini_gpio_config_t stmini_gpio_output_config_t;
typedef stmini_gpio_t stmini_gpio_output_t;
static inline stmini_gpio_output_config_t stmini_gpio_output_config(
    stmini_pin_t pin) {
	return (stmini_gpio_output_config_t){.pin = pin,
	                                     .pull = STMINI_GPIO_PULL_NONE,
	                                     .speed = STMINI_GPIO_SPEED_LOW,
	                                     .initial_level = STMINI_GPIO_LOW,
	                                     .initial_state = STMINI_GPIO_RELEASED,
	                                     ._mode = 1u};
}
static inline void stmini_gpio_output_with_pull(
    stmini_gpio_output_config_t* config, stmini_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void stmini_gpio_output_with_speed(
    stmini_gpio_output_config_t* config, stmini_gpio_speed_t value) {
	if (config != NULL)
		config->speed = value;
}
static inline void stmini_gpio_output_with_initial_level(
    stmini_gpio_output_config_t* config, stmini_gpio_level_t value) {
	if (config != NULL)
		config->initial_level = value;
}
stmini_status_t stmini_gpio_output_build(
    const stmini_gpio_output_config_t* config, stmini_gpio_output_t* driver);
stmini_status_t stmini_gpio_output_deinit(stmini_gpio_output_t* driver);
typedef stmini_gpio_config_t stmini_gpio_open_drain_config_t;
typedef stmini_gpio_t stmini_gpio_open_drain_t;
static inline stmini_gpio_open_drain_config_t stmini_gpio_open_drain_config(
    stmini_pin_t pin) {
	return (stmini_gpio_open_drain_config_t){
	    .pin = pin,
	    .pull = STMINI_GPIO_PULL_NONE,
	    .speed = STMINI_GPIO_SPEED_LOW,
	    .initial_level = STMINI_GPIO_LOW,
	    .initial_state = STMINI_GPIO_RELEASED,
	    ._mode = 2u};
}
static inline void stmini_gpio_open_drain_with_pull(
    stmini_gpio_open_drain_config_t* config, stmini_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void stmini_gpio_open_drain_with_speed(
    stmini_gpio_open_drain_config_t* config, stmini_gpio_speed_t value) {
	if (config != NULL)
		config->speed = value;
}
static inline void stmini_gpio_open_drain_with_initial_state(
    stmini_gpio_open_drain_config_t* config, stmini_gpio_drive_state_t value) {
	if (config != NULL)
		config->initial_state = value;
}
stmini_status_t stmini_gpio_open_drain_build(
    const stmini_gpio_open_drain_config_t* config,
    stmini_gpio_open_drain_t* driver);
stmini_status_t stmini_gpio_open_drain_deinit(stmini_gpio_open_drain_t* driver);
stmini_status_t stmini_gpio_input_read(const stmini_gpio_input_t* driver,
                                       stmini_gpio_level_t* level);
stmini_status_t stmini_gpio_output_write(stmini_gpio_output_t* driver,
                                         stmini_gpio_level_t level);
stmini_status_t stmini_gpio_open_drain_drive_low(
    stmini_gpio_open_drain_t* driver);
stmini_status_t stmini_gpio_open_drain_release(
    stmini_gpio_open_drain_t* driver);
stmini_status_t stmini_gpio_open_drain_read(
    const stmini_gpio_open_drain_t* driver, stmini_gpio_level_t* level);

#endif
