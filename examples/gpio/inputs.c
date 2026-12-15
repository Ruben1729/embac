/* C11 peripheral example; compile against the selected embac device. */
#include <embac/hal/gpio.h>

embac_status_t example_gpio_input_open(embac_pin_t pin,
                                        embac_gpio_pull_t pull,
                                        embac_gpio_input_t* input) {
	embac_gpio_input_config_t config = embac_gpio_input_config(pin);
	embac_gpio_input_with_pull(&config, pull);
	return embac_gpio_input_build(&config, input);
}

embac_status_t example_gpio_input_read(const embac_gpio_input_t* input,
                                        embac_gpio_level_t* level) {
	return embac_gpio_input_read(input, level);
}
