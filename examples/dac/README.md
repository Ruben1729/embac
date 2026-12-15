# DAC

See the [common configuration convention](../README.md). [channel.c](channel.c) configures a caller-selected DAC channel as an internal reference, then shows a bounded raw-value update.

The caller chooses a supported resolution and initial code. The backend rejects out-of-range codes and unsupported configurations, and coordinates shared DAC-block resources without resetting another live channel. Internal-only routing claims no external output pin.

With the software-trigger option shown here, `write_raw()` writes/triggers the selected channel before reporting success. Keep the channel alive until any dependent comparator is deinitialized. Voltage/reference calibration belongs to the application. Currently implemented on `stm32g473cc` (`DAC3` CH1/2); `stm32wb35ce` and `nrf54lm20a` return `EMBAC_ERROR_UNSUPPORTED`.
