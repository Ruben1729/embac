/* C11 hardware PWM example; compile against the selected embac device. */
#include <embac/hal/pwm.h>
#include <stdint.h>

embac_status_t example_pwm_open(embac_pwm_instance_t instance,
                                const embac_clocks_t* clocks, embac_pin_t pin,
                                uint32_t frequency_hz, uint16_t duty_permille,
                                embac_pwm_t* pwm) {
	embac_pwm_config_t config = embac_pwm_config(instance);
	embac_pwm_with_clocks(&config, clocks);
	embac_pwm_with_pin(&config, pin);
	embac_pwm_with_frequency_hz(&config, frequency_hz);
	embac_pwm_with_duty_permille(&config, duty_permille);
	return embac_pwm_build(&config, pwm);
}

embac_status_t example_pwm_set_duty(embac_pwm_t* pwm, uint16_t duty_permille) {
	return embac_pwm_set_duty_permille(pwm, duty_permille);
}
