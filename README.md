# stmini

A C11 HAL with native STM32 drivers for the **STM32WB35CEU6A** and **STM32G473CCT3**. Configuration follows `stmini_<peripheral>_config()`, `stmini_<peripheral>_with_*()`, and `stmini_<peripheral>_build()`.

The public interfaces live in [hal/include/stmini](hal/include/stmini), implementations in [drivers/stm32](drivers/stm32), and instance/pin/IRQ mappings in [devices](devices/README.md). Drivers operate CMSIS registers directly; they do not require STM32Cube HAL or an RTOS. Vendored CMSIS headers and licenses are included, so builds need no downloads.

## Supported drivers

| Peripheral | Implementation / supported scope |
| --- | --- |
| GPIO | Input, push-pull output, open drain; package pin validation and exclusive ownership |
| UART | USART1 and LPUART1; blocking, interrupt, and normal-mode DMA TX/RX; 7/8 payload bits, parity, stop bits, optional RTS/CTS |
| DMA | DMA1/DMA2 channels and DMAMUX routing; 8 channels per controller on G473, 7 on WB35 |
| I2C | I2C-v2 controller write/read with reload beyond 255 bytes; polling target address/receive/transmit and interrupt target mailbox; standard/fast-mode controller timing up to 400 kHz |
| EXTI | GPIO edge routing, reference-counted shared NVIC vectors, event accounting, blocking level wait |
| DAC | G473 DAC3 channels 1/2, internal-only output, 8/12-bit software-triggered values |
| Comparator | G473 COMP1/COMP2 with legal analog/output routes, corresponding DAC3 references and live hysteresis/polarity updates |
| RCC | Startup clock configuration using HSI16 or HSE up to 32 MHz, optional 32.768 kHz LSE, supported AHB/APB dividers |
| Bluetooth (optional) | WB35 CPU2 IPCC transport, connectable legacy advertising, one peripheral connection, declarative GATT services, validated writes, readable values, and notifications |

The analog implementation covers DAC3 and its internal comparator routes on G473. The corresponding build calls return `STMINI_ERROR_UNSUPPORTED` on WB35. PLLs, low-power modes, circular DMA, receive-to-idle, and an RTOS scheduler are outside the supported scope. The optional [Bluetooth API](hal/include/stmini/bluetooth.h) uses ST's pinned CPU2 full stack.

## Build

Requires CMake >=3.21, Ninja for the presets, and `arm-none-eabi-gcc` on PATH. The default build runs the `quality` target with Python and LLVM 21's `clang-format` and `clang-tidy`. Run the following commands from the repository root.

```sh
cmake --preset wb35
cmake --build --preset wb35
cmake --preset g473
cmake --build --preset g473
```

You can also configure directly.

```sh
cmake -S . -B build/wb35 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake \
  -DSTMINI_DEVICE=stm32wb35ce
cmake --build build/wb35
```

Use `stm32g473cc` for the other device. Full part strings `stm32wb35ceu6a` and `stm32g473cct3` are also accepted. One device is selected per build directory. `libstmini.a` contains the device implementation, and `stmini_examples` compiles every [example](examples/README.md) against the real public headers.

By default the build also links all examples into `stmini_linkcheck.elf`, using a small test runtime and a common minimum memory envelope. **This is a link test, not bootable firmware; do not flash it.** Disable it with `STMINI_BUILD_LINKCHECK=OFF`. Application firmware supplies its own startup/vector table, linker script, C runtime, and entry point.

To consume the library in a firmware CMake project, set `STMINI_DEVICE`, use `add_subdirectory()` for this directory, and link the executable to `stmini::device`. `stmini::hal` exports only the interface headers. `STMINI_BUILD_EXAMPLES=OFF` disables example compilation when embedding the library.

## Initialize and use

1. Install a monotonic millisecond source with `stmini_time_set_source(callback, context)`. The callback must be nonblocking, continue advancing while foreground polling runs, and stay correctly scaled across clock changes. A timer/RTOS integration owns this source; stmini does not take over SysTick. Do not call back into the HAL from that callback. Blocking operations, initialization waits, and aborts require it. Timeouts above `INT32_MAX` milliseconds are rejected; normal unsigned tick wraparound is supported.
2. Zero-initialize caller-owned handle storage. Build one clock tree before other drivers using `stmini_clocks_config()` and the application's oscillator settings.
3. Choose peripheral and pin descriptors from `<stmini/device.h>` for the application's wiring.
4. Apply `with_*()` configuration, call `build()`, and check the status before using the handle.
5. Stop transfers and deinitialize dependents before their clocks, DAC references, or DMA channels.

For example, after installing the time source and building `clocks`:

```c
#include <stmini/device.h>
#include <stmini/hal/uart.h>

/* USART1 on PA9/PA10; the application supplies baudrate and persistent storage. */
stmini_uart_config_t config = stmini_uart_config(STMINI_USART1);
stmini_uart_with_clocks(&config, &clocks);
stmini_uart_with_tx_pin(&config, STMINI_PIN_PA9);
stmini_uart_with_rx_pin(&config, STMINI_PIN_PA10);
stmini_uart_with_baudrate(&config, baudrate);
stmini_uart_with_mode(&config, STMINI_UART_MODE_INTERRUPT);
stmini_status_t status = stmini_uart_build(&config, &uart);
```

All handles must remain at stable addresses and must not be copied. Fields prefixed `_` are private implementation state. Ownership is checked independently of handle contents, and a copied handle is rejected. Config objects can be copied and discarded after construction. Failed normal peripheral initialization leaves the output handle unchanged and unwinds its claims. If restoring a failed clock switch also fails, the clock backend latches an I/O fault and retains oscillator reservations until MCU reset, rather than allowing peripheral initialization against an uncertain clock source.

The API assumes serialized foreground access per handle; provide application/RTOS synchronization between tasks. Interrupt masking protects resource registries and transfer transitions on the M4. Callbacks may publish results or perform short unrelated nonblocking work, but must not reenter UART operations or destroy drivers. Blocking operations are foreground-only.

## Interrupts and DMA

`STMINI_DEFAULT_IRQ_HANDLERS=ON` supplies strong forwarding handlers for the selected UART, DMA, and GPIO EXTI vectors. A linker anchor pulls them from the archive so they override startup weak aliases. Shared EXTI vectors keep a usage count; the last owner disables the vector. Owners sharing a vector must request the same priority, otherwise construction reports busy.

Set the option OFF if the application owns those vector functions. Forward to `stmini_uart_on_irq()`, `stmini_dma_channel_on_irq()`, and `stmini_exti_on_irq()`, or call `stmini_device_on_irq(irq_number)` to dispatch all registered instances for a device vector. Do not wire both forwarding paths into one handler. Deinitialization removes live routing before the storage is released.

DMA channels are independently constructed, then exclusively bound to UART by `stmini_uart_with_tx_dma()` / `with_rx_dma()`. They cannot be deinitialized while attached. TX success waits for UART transmission complete after DMA finishes. RX completion checks UART error flags even when the DMA interrupt arrives first. Abort disables requests, stops channels, and quiesces callbacks before returning success. A failed abort retains ownership for a subsequent recovery attempt.

The supported M4 devices have no data cache. DMA buffers must be in supported SRAM: G473's first 96 KiB at `0x20000000` (CCM excluded), or WB35 SRAM at `0x20000000..0x20007fff` / `0x20030000..0x2003ffff`. WB shared SRAM allocation remains the application's responsibility when CPU2 is introduced. DMA requests longer than 65535 bytes and buffers in flash/unsupported regions are rejected. Interrupt and blocking modes can use normal readable TX memory. See the [UART contract](examples/uart/README.md) for callback and buffer lifetimes.

## Clock and analog details

Clock construction is a startup operation accepting the reset MSI/HSI source, not an existing PLL/HSE system-clock plan. It validates before switching, selects voltage range 1, retains conservative flash latency, and owns requested oscillator pins. Deinitialization requires no dependents and returns the system to HSI16 with unity dividers. It disables requested external oscillators; this clock tree assumes exclusive control of those sources, including the backup-domain LSE. Configure a retained RTC outside this initial clock driver.

WB clock construction requires CPU2 not to have been booted. The Bluetooth backend boots CPU2 after clock construction and retains its clock dependencies until reset; clocks cannot be dismantled while the radio is live. Runtime shared clock changes and stop-mode arbitration are not implemented. GPIO PA13/PA14 are reserved for SWD; G473 PG10 and WB35 PH3 are protected as reset/boot connections. Oscillator pins are reserved while their clock source is owned.

Analog startup/reference updates use a conservative two-millisecond settling interval, exceeding the microsecond hardware requirements without introducing another timer dependency. DAC references cannot be deinitialized while comparators borrow them. The two DAC channels share a block without resetting each other. Threshold writes that time out may already have updated the DAC, so application policy must handle that status.

The I2C interrupt target mailbox starts with `stmini_i2c_target_listen()` using caller-owned RX storage. `request()` publishes a completed write at STOP or repeated START; `respond()` installs stable TX storage and releases any queued address. Byte IRQs never invoke application callbacks. Clock stretching is required; RX overflow/bus errors are reported with the request and must not execute a truncated command. Reads may finish early, and over-reads return 0xff. Listening excludes blocking transfers and is stopped by target deinit. See the [I2C notes](examples/i2c/README.md).

I2C controller timing assumes the declared rise/fall times with the analog filter enabled and no digital filter. Standard-mode defaults are 1000/300 ns; fast mode requires explicit appropriate timings. The resulting SCL rate is no faster than the requested maximum. Arbitration loss never generates a STOP that could interfere with another controller. Timeouts attempt STOP, then reset the local transfer state if needed; external devices physically holding the bus still require board/application recovery.

## Verification

Host tests use ST's actual peripheral register layouts with test-only core/MMIO fixtures. They exercise status/progress/ownership and IRQ ordering, not a simulated MCU execution environment. Sanitizers are enabled by default on supported host compilers.

```sh
cd stmini
cmake --preset host-wb35
cmake --build --preset host-wb35
ctest --preset host-wb35
cmake --preset host-g473
cmake --build --preset host-g473
ctest --preset host-g473
```

Each suite covers clock failure rollback, GPIO ownership, UART/LPUART pin/baud differences, blocking/interrupt/DMA completion, simultaneous TX/RX, cancellation, DMA/UART error ordering, I2C reload/NACK/arbitration/target service, EXTI shared vectors, and available analog paths. ARM builds compile and link the entire example collection for both devices with warnings treated as errors. Physical board operation, signal timing, oscillator startup margins, and protocol integration still require hardware bring-up.

For the optional Bluetooth backend, set `STMINI_BUILD_BLUETOOTH=ON` with `STMINI_DEVICE=stm32wb35ce` and link `stmini::bluetooth`. The application linker script must place `.stmini_wpan_ref` at the CPU2 mailbox reference-table address and `.stmini_wpan` in shared SRAM2. See the [transport implementation](drivers/stm32/wb_transport.c) and [CPU2 release notes](third_party/stm32-wpan/wireless/Release_Notes.html). Configure, build, and test with the `host-wb35-bluetooth` preset to run the WB register suite and Bluetooth protocol/API tests. These tests use the ST serializers and a fake command transport.

## License

stmini's original code and documentation are available under the [MIT License](LICENSE). Vendored dependencies are distributed under their [respective licenses](third_party/README.md).
