# embac API examples

These **C11 examples** compile against embac's HAL and selected device backend. Standalone feature examples (such as `runtime/`, `services/`, and `bluetooth/`) include an explicit `main()` showing complete startup wiring from `embac_time_set_source()` through initialization and the foreground loop; CMake passes `-DEMBAC_EXAMPLES_LIBRARY=1` only when compiling all examples together into the `embac_examples` link-check library.

The hardware documentation guided the peripheral categories. Examples use caller-supplied instances, pins, clocks, and parameters, with no product protocol, connector names, or fixed MCU assignments, so the same example code compiles across STM32 (`stm32wb35ce`, `stm32g473cc`) and Nordic nRF (`nrf54lm20a`).

| Folder | Focus |
| --- | --- |
| [uart](uart/README.md) | Blocking, interrupt-driven, and DMA-driven transfers |
| [dma](dma/README.md) | Independent channel configuration and attachment to UART |
| [gpio](gpio/README.md) | Input, push-pull output, and open-drain I/O |
| [i2c](i2c/README.md) | Controller and target configuration |
| [spi](spi/README.md) | Full-duplex SPI controller (`SPIM` EasyDMA on nRF54LM20A) |
| [pwm](pwm/README.md) | Hardware PWM output and live duty updates |
| [adc](adc/README.md) | Single-shot ADC sampling (`SAADC` on nRF54LM20A) |
| [wdt](wdt/README.md) | Hardware watchdog timer start and feed |
| [flash](flash/README.md) | Non-volatile Flash / RRAM erase and write |
| [comparator](comparator/README.md) | Analog comparison with an internal DAC reference |
| [dac](dac/README.md) | Internal-reference channel configuration |
| [rcc](rcc/README.md) | Portable clock sources, crystals, dividers, and target frequencies |
| [exti](exti/README.md) | External-interrupt input (STM32 EXTI / nRF GPIOTE) and bounded wait |
| [bluetooth](bluetooth/README.md) | Unified Bluetooth LE peripheral GAP/GATT service (compiled when `EMBAC_BUILD_BLUETOOTH=ON`) |
| [runtime](runtime/README.md) | Cooperative event loop, software timers, ref-counted PM, and tokenized binary logger |
| [services](services/README.md) | Wear-leveled KV settings store and byte-stream CLI shell |
| [nrf54lm20_bringup](nrf54lm20_bringup/main.c) | Standalone bootable Cortex-M33 bring-up image for nRF54LM20A |

## Configuration convention

All peripherals use `config`, `with_*`, and `build`:

```c
embac_uart_config_t config = embac_uart_config(instance);
embac_uart_with_clocks(&config, clocks);
embac_uart_with_tx_pin(&config, tx_pin);
embac_uart_with_rx_pin(&config, rx_pin);
embac_uart_with_baudrate(&config, baudrate);
embac_uart_with_flow_control(&config, EMBAC_UART_FLOW_CONTROL_NONE);

embac_status_t status = embac_uart_build(&config, uart);
if (status != EMBAC_OK) {
    return status;
}
```

- `embac_<driver>_config(instance)` returns configuration in memory.
- `embac_<driver>_with_*(...)` changes that configuration without touching hardware. Invalid or unsupported combinations are reported by `build()`.
- `embac_<driver>_build(&config, &driver)` validates, claims resources, and initializes the driver. Failure leaves the output handle unchanged and releases resources claimed during that attempt.
- The driver copies the configuration it needs; it does not retain a pointer to a local configuration object.
- All handles use caller-owned storage and explicit `deinit()`. Live handles must remain at stable addresses and must not be copied. No heap is required.

Status values used here include `EMBAC_OK`, `EMBAC_ERROR_INVALID_CONFIGURATION`, `EMBAC_ERROR_UNSUPPORTED`, and `EMBAC_ERROR_RESOURCE_BUSY`. Transfer results may also report timeout, cancellation, or hardware errors. Functions return their status to the caller or explicitly check it; successful initialization must be checked before use.

## Ownership and composition

The device layer supplies typed instance/pin descriptors and selects hardware backends. A BSP or application chooses legal routes and supplies them to these examples. These independent examples do not choose a universal set of pins or interrupt vectors.

Peripheral drivers claim their pins; do not separately initialize GPIO on those same pins. Clock trees and borrowed dependencies must outlive their users. Comparators borrow DAC channels. A UART configured for DMA borrows two distinct, live DMA channels and exclusively binds them while the UART exists. Release the UART before the channels, and release all dependent peripherals before clocks.

The [UART contract](uart/README.md) defines blocking progress reporting, nonblocking completion, cancellation, callback context, and IRQ dispatch. The remaining folders show configuration and small operations; they are not complete protocol or scheduling implementations.
