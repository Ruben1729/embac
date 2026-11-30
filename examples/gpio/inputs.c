/* C11 peripheral example; compile against the selected stmini device. */
#include <stmini/hal/gpio.h>

stmini_status_t example_gpio_input_open(stmini_pin_t pin,
                                        stmini_gpio_pull_t pull,
                                        stmini_gpio_input_t* input) {
	stmini_gpio_input_config_t config = stmini_gpio_input_config(pin);
	stmini_gpio_input_with_pull(&config, pull);
	return stmini_gpio_input_build(&config, input);
}

stmini_status_t example_gpio_input_read(const stmini_gpio_input_t* input,
                                        stmini_gpio_level_t* level) {
	return stmini_gpio_input_read(input, level);
}
