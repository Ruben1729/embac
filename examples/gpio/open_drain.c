/* C11 peripheral example; compile against the selected stmini device. */
#include <stdbool.h>
#include <stmini/hal/gpio.h>

stmini_status_t example_gpio_open_drain_open(stmini_pin_t pin,
                                             stmini_gpio_pull_t pull,
                                             stmini_gpio_open_drain_t* line) {
	stmini_gpio_open_drain_config_t config = stmini_gpio_open_drain_config(pin);
	stmini_gpio_open_drain_with_initial_state(&config, STMINI_GPIO_RELEASED);
	stmini_gpio_open_drain_with_pull(&config, pull);
	stmini_gpio_open_drain_with_speed(&config, STMINI_GPIO_SPEED_LOW);
	return stmini_gpio_open_drain_build(&config, line);
}

stmini_status_t example_gpio_open_drain_set(stmini_gpio_open_drain_t* line,
                                            bool drive_low) {
	if (drive_low) {
		return stmini_gpio_open_drain_drive_low(line);
	}
	return stmini_gpio_open_drain_release(line);
}
