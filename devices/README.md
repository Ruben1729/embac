# Device definitions

Each device directory contains a CMake selection file (`device.cmake`), public device descriptors (`include/embac_device_defs.h`), and a `device.c` table for peripheral instances, registers, clocks, interrupts, and pin availability.

| CMake selection | Actual part | Core | Family |
| --- | --- | --- | --- |
| `stm32wb35ce` | STM32WB35CEU6A | Cortex-M4 (64 MHz) | `stm32` |
| `stm32g473cc` | STM32G473CCT3 | Cortex-M4 (170 MHz) | `stm32` |
| `nrf54lm20a` (alias `nrf54lm20`) | nRF54LM20A | Cortex-M33 (128 MHz) | `nrf` |

The build compiles one selected `device.c`. Pin identifiers use `EMBAC_PIN(port, index)` with a 5-bit pin index (`0..31`) so both 16-pin STM32 ports and 32-pin nRF ports share the same `embac_pin_t` representation.

## STM32 devices (`stm32wb35ce`, `stm32g473cc`)

| Definition | WB35 | G473 |
| --- | --- | --- |
| USART1 / LPUART1 | Both available | Both available |
| I2C1 / I2C2 / I2C3 | I2C1 and I2C3 | All three |
| DMA1 / DMA2 channels | 1–7 on each | 1–8 on each |
| Internal DAC/comparator path | Unsupported | DAC3 CH1/2 → COMP1/2 |
| Bluetooth driver | `stm32wb-ipcc` (CPU2) | Unsupported |

## Nordic nRF54LM20A (`nrf54lm20a`)

| Definition | Instances / scope |
| --- | --- |
| GPIO ports | `P0` (8 pins, low-power domain), `P1` (32 pins, peripheral), `P2` (12 pins, MCU), `P3` (16 pins, peripheral) |
| Clocks | `EMBAC_CLOCKS`: 64 MHz `HFINT` / 128 MHz PLL, optional 32 MHz `HFXO`, optional 32.768 kHz `LFXO` (reserves `P0.00`/`P0.01`) |
| UARTE | `EMBAC_UARTE00` (`P2`), `EMBAC_UARTE20`/`21`/`22` (`P1`/`P3`), `EMBAC_UARTE30` (`P0`); built-in EasyDMA, 512 KiB Data RAM validation |
| TWIM / TWIS (I2C) | `EMBAC_TWIM20`/`21`/`22` (`P1`/`P3`), `EMBAC_TWIM30` (`P0`); aliases `EMBAC_I2C20`–`30`; shares hardware slots `20`/`21`/`22`/`30` with `UARTE` (mutual exclusion enforced at `build()`) |
| EXTI | `GPIOTE20` (8 channels) |
| Bluetooth driver | `nrf54l-sdc` (unified `embac_bt_*` HAL over pluggable SDC/MPSL transport) |
