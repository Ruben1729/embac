/* C11 peripheral example; compile against the selected stmini device. */
#include <stmini/hal/gpio.h>

stmini_status_t example_gpio_output_open(stmini_pin_t pin,
                                         stmini_gpio_level_t initial_level,
                                         stmini_gpio_output_t* output) {
	stmini_gpio_output_config_t config = stmini_gpio_output_config(pin);
	stmini_gpio_output_with_initial_level(&config, initial_level);
	stmini_gpio_output_with_pull(&config, STMINI_GPIO_PULL_NONE);
	stmini_gpio_output_with_speed(&config, STMINI_GPIO_SPEED_LOW);
	return stmini_gpio_output_build(&config, output);
}

stmini_status_t example_gpio_output_write(stmini_gpio_output_t* output,
                                          stmini_gpio_level_t level) {
	return stmini_gpio_output_write(output, level);
}
