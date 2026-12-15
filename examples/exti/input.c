/* C11 peripheral example; compile against the selected embac device. */
#include <stdint.h>
#include <embac/hal/exti.h>

embac_status_t example_exti_input_open(embac_pin_t pin,
                                        embac_gpio_pull_t pull,
                                        embac_exti_edge_t edge,
                                        uint8_t interrupt_priority,
                                        embac_exti_input_t* input) {
	embac_exti_input_config_t config = embac_exti_input_config(pin);
	embac_exti_input_with_pull(&config, pull);
	embac_exti_input_with_edge(&config, edge);
	embac_exti_input_with_interrupt_priority(&config, interrupt_priority);
	return embac_exti_input_build(&config, input);
}

embac_status_t example_exti_wait(embac_exti_input_t* input,
                                  embac_gpio_level_t level,
                                  uint32_t timeout_ms) {
	return embac_exti_input_wait_for_level(input, level, timeout_ms);
}
