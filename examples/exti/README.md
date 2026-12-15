# EXTI

See the [common configuration convention](../README.md). [input.c](input.c) configures a caller-selected input pin, pull, edge, and interrupt priority, then shows a bounded wait for a level.

The driver owns the pin and interrupt routing (STM32 `EXTI`/`SYSCFG` or nRF54L `GPIOTE20` channels), replacing a separate GPIO input on that pin. The backend validates line/channel conflicts and priorities, and supports shared interrupt-vector dispatch. The caller selects an edge that can wake a wait for the requested level.

`wait_for_level()` checks the existing level and arms/rechecks the interrupt condition without losing an assertion in between. A condition already present completes immediately. Application debounce, acknowledgement, and protocol decisions remain above this API.
