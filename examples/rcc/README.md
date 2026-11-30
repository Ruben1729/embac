# RCC and clocks

See the [common configuration convention](../README.md). [clocks.c](clocks.c) configures caller-selected crystal frequencies and a system-clock source, with unity bus dividers and an oscillator startup timeout.

The device backend implements the clock-register layout, validates legal sources/dividers, reserves oscillator pins, and handles clock/power/flash sequencing. Frequencies must describe the caller's actual oscillator hardware. The example does not choose a board, PLL plan, RTC, or radio configuration.

Keep the resulting clock tree alive until all dependent drivers are released. Runtime clock changes require coordinated peripheral timing updates and are outside this example.
