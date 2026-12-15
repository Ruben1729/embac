/* embac: C11 peripheral interface. Fields prefixed _ are
 * implementation-private. */
#ifndef EMBAC_HAL_GPIO_H
#define EMBAC_HAL_GPIO_H

#include "clocks.h"
typedef enum { EMBAC_GPIO_LOW, EMBAC_GPIO_HIGH } embac_gpio_level_t;
typedef enum {
	EMBAC_GPIO_PULL_NONE,
	EMBAC_GPIO_PULL_UP,
	EMBAC_GPIO_PULL_DOWN
} embac_gpio_pull_t;
typedef enum {
	EMBAC_GPIO_SPEED_LOW,
	EMBAC_GPIO_SPEED_MEDIUM,
	EMBAC_GPIO_SPEED_HIGH,
	EMBAC_GPIO_SPEED_VERY_HIGH
} embac_gpio_speed_t;
typedef enum {
	EMBAC_GPIO_DRIVEN_LOW,
	EMBAC_GPIO_RELEASED
} embac_gpio_drive_state_t;
typedef struct {
	embac_pin_t pin;
	embac_gpio_pull_t pull;
	embac_gpio_speed_t speed;
	embac_gpio_level_t initial_level;
	embac_gpio_drive_state_t initial_state;
	uint8_t _mode;
} embac_gpio_config_t;
typedef struct {
	const void* _self;
	const embac_clocks_t* _clocks;
	embac_pin_t _pin;
	uint8_t _mode;
} embac_gpio_t;
typedef embac_gpio_config_t embac_gpio_input_config_t;
typedef embac_gpio_t embac_gpio_input_t;
static inline embac_gpio_input_config_t embac_gpio_input_config(
    embac_pin_t pin) {
	return (embac_gpio_input_config_t){.pin = pin,
	                                    .pull = EMBAC_GPIO_PULL_NONE,
	                                    .speed = EMBAC_GPIO_SPEED_LOW,
	                                    .initial_level = EMBAC_GPIO_LOW,
	                                    .initial_state = EMBAC_GPIO_RELEASED,
	                                    ._mode = 0u};
}
static inline void embac_gpio_input_with_pull(
    embac_gpio_input_config_t* config, embac_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
embac_status_t embac_gpio_input_build(
    const embac_gpio_input_config_t* config, embac_gpio_input_t* driver);
embac_status_t embac_gpio_input_deinit(embac_gpio_input_t* driver);
typedef embac_gpio_config_t embac_gpio_output_config_t;
typedef embac_gpio_t embac_gpio_output_t;
static inline embac_gpio_output_config_t embac_gpio_output_config(
    embac_pin_t pin) {
	return (embac_gpio_output_config_t){.pin = pin,
	                                     .pull = EMBAC_GPIO_PULL_NONE,
	                                     .speed = EMBAC_GPIO_SPEED_LOW,
	                                     .initial_level = EMBAC_GPIO_LOW,
	                                     .initial_state = EMBAC_GPIO_RELEASED,
	                                     ._mode = 1u};
}
static inline void embac_gpio_output_with_pull(
    embac_gpio_output_config_t* config, embac_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void embac_gpio_output_with_speed(
    embac_gpio_output_config_t* config, embac_gpio_speed_t value) {
	if (config != NULL)
		config->speed = value;
}
static inline void embac_gpio_output_with_initial_level(
    embac_gpio_output_config_t* config, embac_gpio_level_t value) {
	if (config != NULL)
		config->initial_level = value;
}
embac_status_t embac_gpio_output_build(
    const embac_gpio_output_config_t* config, embac_gpio_output_t* driver);
embac_status_t embac_gpio_output_deinit(embac_gpio_output_t* driver);
typedef embac_gpio_config_t embac_gpio_open_drain_config_t;
typedef embac_gpio_t embac_gpio_open_drain_t;
static inline embac_gpio_open_drain_config_t embac_gpio_open_drain_config(
    embac_pin_t pin) {
	return (embac_gpio_open_drain_config_t){
	    .pin = pin,
	    .pull = EMBAC_GPIO_PULL_NONE,
	    .speed = EMBAC_GPIO_SPEED_LOW,
	    .initial_level = EMBAC_GPIO_LOW,
	    .initial_state = EMBAC_GPIO_RELEASED,
	    ._mode = 2u};
}
static inline void embac_gpio_open_drain_with_pull(
    embac_gpio_open_drain_config_t* config, embac_gpio_pull_t value) {
	if (config != NULL)
		config->pull = value;
}
static inline void embac_gpio_open_drain_with_speed(
    embac_gpio_open_drain_config_t* config, embac_gpio_speed_t value) {
	if (config != NULL)
		config->speed = value;
}
static inline void embac_gpio_open_drain_with_initial_state(
    embac_gpio_open_drain_config_t* config, embac_gpio_drive_state_t value) {
	if (config != NULL)
		config->initial_state = value;
}
embac_status_t embac_gpio_open_drain_build(
    const embac_gpio_open_drain_config_t* config,
    embac_gpio_open_drain_t* driver);
embac_status_t embac_gpio_open_drain_deinit(embac_gpio_open_drain_t* driver);
embac_status_t embac_gpio_input_read(const embac_gpio_input_t* driver,
                                       embac_gpio_level_t* level);
embac_status_t embac_gpio_output_write(embac_gpio_output_t* driver,
                                         embac_gpio_level_t level);
embac_status_t embac_gpio_open_drain_drive_low(
    embac_gpio_open_drain_t* driver);
embac_status_t embac_gpio_open_drain_release(
    embac_gpio_open_drain_t* driver);
embac_status_t embac_gpio_open_drain_read(
    const embac_gpio_open_drain_t* driver, embac_gpio_level_t* level);

#endif
