/* embac: C11 hardware PWM interface. */
#ifndef EMBAC_HAL_PWM_H
#define EMBAC_HAL_PWM_H

#include "gpio.h"

typedef struct {
	embac_pwm_instance_t instance;
	const embac_clocks_t* clocks;
	embac_pin_t pin;
	uint32_t frequency_hz;
	uint16_t duty_permille; /* 0..1000 */
} embac_pwm_config_t;

typedef struct {
	const void* _self;
	embac_pwm_instance_t _instance;
	const embac_clocks_t* _clocks;
	embac_pin_t _pin;
	uint32_t _top;
	uint16_t _duty_permille;
	uint16_t _seq_duty;
} embac_pwm_t;

static inline embac_pwm_config_t embac_pwm_config(
    embac_pwm_instance_t instance) {
	return (embac_pwm_config_t){.instance = instance,
	                            .pin = EMBAC_PIN_NONE,
	                            .frequency_hz = 1000u,
	                            .duty_permille = 0u};
}
static inline void embac_pwm_with_clocks(embac_pwm_config_t* config,
                                         const embac_clocks_t* value) {
	if (config)
		config->clocks = value;
}
static inline void embac_pwm_with_pin(embac_pwm_config_t* config,
                                      embac_pin_t value) {
	if (config)
		config->pin = value;
}
static inline void embac_pwm_with_frequency_hz(embac_pwm_config_t* config,
                                               uint32_t value) {
	if (config)
		config->frequency_hz = value;
}
static inline void embac_pwm_with_duty_permille(embac_pwm_config_t* config,
                                                uint16_t value) {
	if (config)
		config->duty_permille = value;
}

embac_status_t embac_pwm_build(const embac_pwm_config_t* config,
                               embac_pwm_t* driver);
embac_status_t embac_pwm_deinit(embac_pwm_t* driver);
embac_status_t embac_pwm_set_duty_permille(embac_pwm_t* driver,
                                           uint16_t duty_permille);

#endif
