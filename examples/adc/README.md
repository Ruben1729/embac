# ADC

See the [common configuration convention](../README.md). [single_shot.c](single_shot.c) configures a single-shot ADC channel (8/10/12/14-bit) on a caller-selected pin and performs a bounded raw conversion via `embac_adc_read_raw()`.

Implemented on nRF54LM20A (14-bit `SAADC`); STM32 currently returns `EMBAC_ERROR_UNSUPPORTED`.
