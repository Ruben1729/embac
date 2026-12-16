# PWM

See the [common configuration convention](../README.md). [channel.c](channel.c) configures a hardware PWM output pin with caller-supplied frequency and initial duty cycle (`0..1000` permille), and exposes live duty updates via `embac_pwm_set_duty_permille()`.

Implemented on nRF54LM20A (`PWM20`/`21`); STM32 currently returns `EMBAC_ERROR_UNSUPPORTED`.
