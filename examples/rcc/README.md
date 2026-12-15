# Clocks (RCC / nRF CLOCK)

See the [common configuration convention](../README.md). [clocks.c](clocks.c) configures caller-selected high-frequency and low-frequency crystal frequencies, a portable system-clock source (`EMBAC_CLOCK_SOURCE_INTERNAL`, `EMBAC_CLOCK_SOURCE_EXTERNAL_CRYSTAL`, or `EMBAC_CLOCK_SOURCE_PLL`), and an optional target system frequency (`target_system_hz` selects 64 MHz or 128 MHz on nRF54LM20A and is ignored on STM32, where `system_source` and crystal frequency determine the clock rate).

The selected device backend implements the hardware clock registers (STM32 `RCC` or nRF `CLOCK` + `OSCILLATORS`), validates legal sources/dividers, reserves oscillator pins, and handles sequencing and rollback on timeout. Frequencies must describe the caller's actual crystal hardware.

Keep the resulting clock tree alive until all dependent drivers are released. Runtime clock changes require coordinated peripheral timing updates and are outside this example.
