/* C11 peripheral example; compile against the selected embac device. */
#include <embac/hal/gpio.h>

embac_status_t example_gpio_output_open(embac_pin_t pin,
                                         embac_gpio_level_t initial_level,
                                         embac_gpio_output_t* output) {
	embac_gpio_output_config_t config = embac_gpio_output_config(pin);
	embac_gpio_output_with_initial_level(&config, initial_level);
	embac_gpio_output_with_pull(&config, EMBAC_GPIO_PULL_NONE);
	embac_gpio_output_with_speed(&config, EMBAC_GPIO_SPEED_LOW);
	return embac_gpio_output_build(&config, output);
}

embac_status_t example_gpio_output_write(embac_gpio_output_t* output,
                                          embac_gpio_level_t level) {
	return embac_gpio_output_write(output, level);
}
