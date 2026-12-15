# embac

A transparent, zero-magic C11 HAL with direct-register native drivers for **STM32** (**STM32WB35CEU6A**, **STM32G473CCT3**) and **Nordic nRF** (**nRF54LM20A**). Configuration follows `embac_<peripheral>_config()`, `embac_<peripheral>_with_*()`, and `embac_<peripheral>_build()`.

The public vendor-neutral interfaces live in [hal/include/embac](hal/include/embac), shared HAL logic (such as the unified Bluetooth frontend) in [hal/src](hal/src), silicon drivers in [drivers/stm32](drivers/stm32) and [drivers/nrf](drivers/nrf), and per-chip instance/pin/IRQ mappings in [devices](devices/README.md). Drivers operate hardware registers directly; they do not require Devicetree, Kconfig, STM32Cube HAL, Zephyr, or an RTOS.

## Supported devices and drivers

| Peripheral | STM32 (`stm32wb35ce`, `stm32g473cc`) | Nordic nRF (`nrf54lm20a`) |
| --- | --- | --- |
| GPIO | Input, push-pull output, open drain; package pin validation and exclusive ownership (16-pin ports) | Input, push-pull output, open drain (`S0D1`/`H0D1`); 66-pin validation across `P0`–`P3` (up to 32-pin ports) |
| UART | `USART1` and `LPUART1`; blocking, interrupt, and normal-mode DMA TX/RX; 7/8 bits, parity, stop bits, RTS/CTS | `UARTE00`, `UARTE20`–`22`, `UARTE30`; built-in EasyDMA for blocking/async modes; power-domain pin checks and shared-slot exclusion |
| DMA | `DMA1`/`DMA2` channels and `DMAMUX` routing (8 ch/ctrl on G473, 7 on WB35) | Peripheral-integrated EasyDMA (`embac_dma_channel_build()` returns `EMBAC_ERROR_UNSUPPORTED`) |
| I2C | `I2C1`–`I2C3` (v2) controller up to 400 kHz; polling & interrupt target mailbox | `TWIM20`–`22`, `TWIM30` controller up to 1 MHz; `TWIS` polling & interrupt target mailbox; shared-slot exclusion with `UARTE` |
| EXTI | GPIO edge routing, reference-counted shared NVIC vectors, blocking level wait | `GPIOTE20` channel allocation, rising/falling/both edges, shared IRQ ref-counting, blocking level wait |
| DAC / Comparator | G473 `DAC3` CH1/2 → `COMP1`/`COMP2` (`UNSUPPORTED` on WB35) | Returns `EMBAC_ERROR_UNSUPPORTED` |
| Clocks | Startup clock tree (`HSI16`, `HSE`, WB 64 MHz PLL, optional 32.768 kHz `LSE`, AHB/APB dividers) | `CLOCK` + `OSCILLATORS` (64 MHz `HFINT` / 128 MHz PLL, optional 32 MHz `HFXO` & 32.768 kHz `LFXO`) |
| Bluetooth (optional) | Unified `embac_bt_*` HAL → `stm32wb-ipcc` driver (CPU2 IPCC + ST WPAN ACI) | Unified `embac_bt_*` HAL → `nrf54l-sdc` driver (pluggable SDC/MPSL transport) |

## Unified Bluetooth architecture

Bluetooth is split into two explicit layers so application code is identical across STM32 and nRF:

1. **Unified HAL frontend** ([hal/include/embac/bluetooth.h](hal/include/embac/bluetooth.h), [hal/src/bluetooth.c](hal/src/bluetooth.c)): owns handle validation, state machine (`CONFIGURED` → `BOOTING` → `READY` ↔ `ADVERTISING` → `CONNECTED`), declarative GATT service/characteristic registration, MTU capacity checks, reentrancy guards, and callback delivery.
2. **Lower-level platform drivers** ([hal/include/embac/hal/bluetooth_driver.h](hal/include/embac/hal/bluetooth_driver.h)):
   - **STM32WB35** (`stm32wb-ipcc` in [drivers/stm32/wb_bluetooth.c](drivers/stm32/wb_bluetooth.c)): boots CPU2 over IPCC and drives ST's pinned WPAN ACI command serializers.
   - **nRF54LM20A** (`nrf54l-sdc` in [drivers/nrf/nrf_bluetooth.c](drivers/nrf/nrf_bluetooth.c)): bridges the unified HAL to the [nRF Bluetooth transport contract](drivers/nrf/nrf_bt_transport.h), allowing application firmware to link Nordic's SoftDevice Controller + MPSL (or a custom HCI controller) without changing application code.

## Build

Requires CMake >=3.21, Ninja for the presets, and `arm-none-eabi-gcc` on PATH for ARM builds. The default build runs the `quality` target with Python and LLVM's `clang-format` and `clang-tidy` (disable with `-DCHECK_QUALITY_ON_BUILD=OFF` if not installed).

```sh
cmake --preset wb35
cmake --build --preset wb35

cmake --preset g473
cmake --build --preset g473

cmake --preset nrf54lm20
cmake --build --preset nrf54lm20
```

You can also configure directly with `-DEMBAC_DEVICE=stm32wb35ce`, `stm32g473cc`, or `nrf54lm20a` (full/short aliases `stm32wb35ceu6a`, `stm32g473cct3`, and `nrf54lm20` are also accepted). One device is selected per build directory. `libembac.a` contains the device implementation, and `embac_examples` compiles every [example](examples/README.md) against the public headers.

To consume the library in a firmware CMake project, set `EMBAC_DEVICE`, use `add_subdirectory()`, and link to `embac::device` (and optionally `embac::bluetooth` with `EMBAC_BUILD_BLUETOOTH=ON`). `embac::hal` exports only the interface headers.

## Initialize and use

1. Install a monotonic millisecond source with `embac_time_set_source(callback, context)`.
2. Zero-initialize caller-owned handle storage. Build one clock tree first using `embac_clocks_config(EMBAC_CLOCKS)`.
3. Choose peripheral and pin descriptors from `<embac/device.h>` for the selected chip.
4. Apply `with_*()` configuration, call `build()`, and check the returned `embac_status_t`.
5. Stop transfers and deinitialize dependents before their clocks, DAC references, or DMA channels.

Example on **nRF54LM20A**:

```c
#include <embac/device.h>
#include <embac/hal/clocks.h>
#include <embac/hal/uart.h>

embac_clocks_t clocks = {0};
embac_clocks_config_t ccfg = embac_clocks_config(EMBAC_CLOCKS);
embac_clocks_with_system_source(&ccfg, EMBAC_CLOCK_SOURCE_PLL); /* 128 MHz */
embac_clocks_with_hf_crystal_hz(&ccfg, 32000000u);
embac_clocks_build(&ccfg, &clocks);

embac_uart_t uart = {0};
embac_uart_config_t ucfg = embac_uart_config(EMBAC_UARTE20);
embac_uart_with_clocks(&ucfg, &clocks);
embac_uart_with_tx_pin(&ucfg, EMBAC_PIN_P1_04);
embac_uart_with_rx_pin(&ucfg, EMBAC_PIN_P1_05);
embac_uart_with_baudrate(&ucfg, 115200u);
embac_uart_with_mode(&ucfg, EMBAC_UART_MODE_INTERRUPT);
embac_status_t status = embac_uart_build(&ucfg, &uart);
```

All handles must remain at stable addresses and must not be copied. Config objects can be copied and discarded after `build()`. Failed initialization leaves the output handle unchanged and unwinds all claimed pins, slots, IRQs, and clock references.

## Verification

Host tests exercise direct register layouts, status/ownership/rollback rules, IRQ ordering, and the unified Bluetooth HAL on PC without hardware.

```sh
cmake --preset host-wb35 && cmake --build --preset host-wb35 && ctest --preset host-wb35
cmake --preset host-g473 && cmake --build --preset host-g473 && ctest --preset host-g473
cmake --preset host-nrf54lm20 && cmake --build --preset host-nrf54lm20 && ctest --preset host-nrf54lm20
cmake --preset host-wb35-bluetooth && cmake --build --preset host-wb35-bluetooth && ctest --preset host-wb35-bluetooth
cmake --preset host-nrf54lm20-bluetooth && cmake --build --preset host-nrf54lm20-bluetooth && ctest --preset host-nrf54lm20-bluetooth
```

## License

embac's original code and documentation are available under the [MIT License](LICENSE). Vendored dependencies are distributed under their [respective licenses](third_party/README.md).
