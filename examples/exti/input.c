/* C11 peripheral example; compile against the selected stmini device. */
#include <stdint.h>
#include <stmini/hal/exti.h>

stmini_status_t example_exti_input_open(stmini_pin_t pin,
                                        stmini_gpio_pull_t pull,
                                        stmini_exti_edge_t edge,
                                        uint8_t interrupt_priority,
                                        stmini_exti_input_t* input) {
	stmini_exti_input_config_t config = stmini_exti_input_config(pin);
	stmini_exti_input_with_pull(&config, pull);
	stmini_exti_input_with_edge(&config, edge);
	stmini_exti_input_with_interrupt_priority(&config, interrupt_priority);
	return stmini_exti_input_build(&config, input);
}

stmini_status_t example_exti_wait(stmini_exti_input_t* input,
                                  stmini_gpio_level_t level,
                                  uint32_t timeout_ms) {
	return stmini_exti_input_wait_for_level(input, level, timeout_ms);
}
