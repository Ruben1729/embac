/* C11 peripheral example; compile against the selected embac device. */
#include <stdbool.h>
#include <embac/hal/gpio.h>

embac_status_t example_gpio_open_drain_open(embac_pin_t pin,
                                             embac_gpio_pull_t pull,
                                             embac_gpio_open_drain_t* line) {
	embac_gpio_open_drain_config_t config = embac_gpio_open_drain_config(pin);
	embac_gpio_open_drain_with_initial_state(&config, EMBAC_GPIO_RELEASED);
	embac_gpio_open_drain_with_pull(&config, pull);
	embac_gpio_open_drain_with_speed(&config, EMBAC_GPIO_SPEED_LOW);
	return embac_gpio_open_drain_build(&config, line);
}

embac_status_t example_gpio_open_drain_set(embac_gpio_open_drain_t* line,
                                            bool drive_low) {
	if (drive_low) {
		return embac_gpio_open_drain_drive_low(line);
	}
	return embac_gpio_open_drain_release(line);
}
