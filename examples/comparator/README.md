# Comparator

See the [common configuration convention](../README.md). [comparator.c](comparator.c) configures a caller-selected comparator with an analog positive-input pin, an internal DAC reference, hysteresis, output polarity, and an output pin.

The backend validates the requested input/reference/output routes. It owns the analog/output pins; callers do not create separate GPIO drivers for them. Comparison and output routing run in hardware.

Build the [DAC channel](../dac/README.md) with an initial threshold first, and keep its handle alive at a stable address until the comparator is deinitialized. Non-inverted output is HIGH when the positive input exceeds the reference. The example sets no application threshold or fixed pin assignment. Currently implemented on `stm32g473cc` (`COMP1`/`COMP2`); `stm32wb35ce` and `nrf54lm20a` return `EMBAC_ERROR_UNSUPPORTED`.
