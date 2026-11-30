# stmini API examples

These **C11 examples** compile against stmini's HAL and selected device backend. CMake builds them as the `stmini_examples` object library. They are reusable helper functions; standalone firmware still supplies startup code, vectors, a time source, and application logic.

The hardware documentation guided the initial peripheral categories only. Examples use caller-supplied instances, pins, clocks, and parameters, with no product protocol, connector names, or fixed MCU assignments. Bluetooth remains deferred. DMA is included to explore its composition with UART.

| Folder | Focus |
| --- | --- |
| [uart](uart/README.md) | Blocking, interrupt-driven, and DMA-driven transfers |
| [dma](dma/README.md) | Independent channel configuration and attachment to UART |
| [gpio](gpio/README.md) | Input, push-pull output, and open-drain I/O |
| [i2c](i2c/README.md) | Controller and target configuration |
| [comparator](comparator/README.md) | Analog comparison with an internal DAC reference |
| [dac](dac/README.md) | Internal-reference channel configuration |
| [rcc](rcc/README.md) | Clock sources and bus dividers |
| [exti](exti/README.md) | External-interrupt input and bounded wait |

## Configuration convention

All peripherals use `config`, `with_*`, and `build`:

```c
stmini_uart_config_t config = stmini_uart_config(instance);
stmini_uart_with_clocks(&config, clocks);
stmini_uart_with_tx_pin(&config, tx_pin);
stmini_uart_with_rx_pin(&config, rx_pin);
stmini_uart_with_baudrate(&config, baudrate);
stmini_uart_with_flow_control(&config, STMINI_UART_FLOW_CONTROL_NONE);

stmini_status_t status = stmini_uart_build(&config, uart);
if (status != STMINI_OK) {
    return status;
}
```

- `stmini_<driver>_config(instance)` returns configuration in memory.
- `stmini_<driver>_with_*(...)` changes that configuration without touching hardware. Invalid or unsupported combinations are reported by `build()`.
- `stmini_<driver>_build(&config, &driver)` validates, claims resources, and initializes the driver. Failure leaves the output handle unchanged and releases resources claimed during that attempt.
- The driver copies the configuration it needs; it does not retain a pointer to a local configuration object.
- All handles use caller-owned storage and explicit `deinit()`. Live handles must remain at stable addresses and must not be copied. No heap is required.

Status values used here include `STMINI_OK`, `STMINI_ERROR_INVALID_CONFIGURATION`, `STMINI_ERROR_UNSUPPORTED`, and `STMINI_ERROR_RESOURCE_BUSY`. Transfer results may also report timeout, cancellation, or hardware errors. Functions return their status to the caller or explicitly check it; successful initialization must be checked before use.

## Ownership and composition

The device layer supplies typed instance/pin descriptors and selects hardware backends. A BSP or application chooses legal routes and supplies them to these examples. These independent examples do not choose a universal set of pins or interrupt vectors.

Peripheral drivers claim their pins; do not separately initialize GPIO on those same pins. Clock trees and borrowed dependencies must outlive their users. Comparators borrow DAC channels. A UART configured for DMA borrows two distinct, live DMA channels and exclusively binds them while the UART exists. Release the UART before the channels, and release all dependent peripherals before clocks.

The [UART contract](uart/README.md) defines blocking progress reporting, nonblocking completion, cancellation, callback context, and IRQ dispatch. The remaining folders show configuration and small operations; they are not complete protocol or scheduling implementations.
