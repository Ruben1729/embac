# Device definitions

Each device directory contains a CMSIS selection file and tables for peripheral instances, registers, clocks, interrupts, and pin routes.

| CMake selection | Actual part | Package |
| --- | --- | --- |
| `stm32wb35ce` | STM32WB35CEU6A | UFQFPN48 |
| `stm32g473cc` | STM32G473CCT3 | LQFP48 |

The build compiles one selected `device.c`. Public descriptors such as `STMINI_USART1` identify instances; shared drivers supply their implementation. GPIO masks reject pins absent from the selected package. Route tables choose alternate functions and validate pin/peripheral combinations. DMA descriptors include register addresses, NVIC vectors, flag shifts, and each device's different DMAMUX channel layout.

| Definition | WB35 | G473 |
| --- | --- | --- |
| USART1 / LPUART1 | Both available | Both available |
| I2C1 / I2C2 / I2C3 | I2C1 and I2C3 | All three |
| DMA1 / DMA2 channels | 1–7 on each | 1–8 on each |
| Internal DAC/comparator path implemented | Unsupported | DAC3 CH1/2 → COMP1/2 |

For LPUART1 on PA2/PA3, WB35 uses AF8 and G473 uses AF12.

Register layouts and bit definitions come from the vendored ST CMSIS files. Pin routing was cross-checked with [STM32WB35 pin definitions](https://www.st.com/resource/en/datasheet/stm32wb55cg.pdf), [STM32G473 pin definitions](https://www.st.com/resource/en/datasheet/stm32g473cc.pdf), and [STM32G4 comparator routing](https://www.st.com/resource/en/product_training/STM32G4-Analog-Comparators_COMP.pdf). Route/instance facts were also checked against [stm32-data generated chip metadata](https://github.com/embassy-rs/stm32-data-generated/tree/main/data/chips), using the matching part entries.
