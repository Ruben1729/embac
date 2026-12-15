# UART: blocking, interrupts, and DMA

These C11 examples compile against the HAL. See the [common conventions](../README.md) and [implementation/integration notes](../../README.md).

| Mode | Configuration example | Transfer implementation | Calling behavior |
| --- | --- | --- | --- |
| Blocking | [blocking.c](blocking.c) | CPU polls the UART | Call returns after completion, error, or timeout |
| Interrupt | [interrupt.c](interrupt.c) | UART ISR moves bytes | Start returns promptly; callback reports completion |
| DMA | [dma.c](dma.c) | DMA moves bytes; UART/DMA IRQs handle completion/errors | Same nonblocking transfer API and callbacks |

[common.h](common.h) supplies caller-selected instance/pins/clocks/baud rate and a common 8N1 configuration with flow control disabled. Those are example framing choices, not a product protocol. Each mode adds its execution settings and calls `embac_uart_build()`. Change the common configuration functions to explore parity, framing, or hardware flow control; RTS/CTS would also require valid pin routes.

The public mode values are `EMBAC_UART_MODE_BLOCKING`, `EMBAC_UART_MODE_INTERRUPT`, and `EMBAC_UART_MODE_DMA`. Backends reject unsupported modes or invalid combinations. A configured handle uses its selected mode; switching modes requires releasing and reconstructing it.

## Blocking

`embac_uart_write_blocking()` and `embac_uart_read_blocking()` take an explicit timeout and an output byte count. Success means the entire requested buffer was processed; errors/timeouts still report partial progress. Each timeout covers the whole operation, not a fresh timeout for each byte.

TX success waits until the final stop bit has left the UART. A partial/error TX byte count describes bytes accepted by the peripheral, not a guarantee that all of them reached the wire. RX counts describe bytes stored in the destination. Returning an error does not undo bytes already transmitted or consumed. The driver stops accessing the caller's buffers before returning.

`example_uart_blocking_exchange()` demonstrates initialization, write, read, and checked cleanup, with independent write/read timeouts. It assumes no packet format. The caller owns the UART storage, so it can retain/retry cleanup if deinitialization fails.

## Interrupt-driven transfers

Combine [interrupt.c](interrupt.c) with [async.c](async.c). The mode configuration sets an interrupt priority. The nonblocking transfer signatures are:

```c
embac_status_t embac_uart_write_async(
    embac_uart_t *uart,
    const uint8_t *data,
    size_t length,
    void (*complete)(void *user, embac_status_t status, size_t transferred),
    void *user);

embac_status_t embac_uart_read_async(
    embac_uart_t *uart,
    uint8_t *data,
    size_t length,
    void (*complete)(void *user, embac_status_t status, size_t transferred),
    void *user);
```

A start status describes acceptance, not transfer success. A rejected start borrows no buffer and calls no callback. Every accepted transfer reports exactly one terminal callback: success, cancellation, or hardware error, with a byte count. An accepted transfer can finish before the start call returns; `async.c` prepares completion state before starting it.

Callbacks normally run in interrupt context. `embac_uart_abort()` may deliver cancellation callbacks in its caller's context. Callbacks must be short and nonblocking. The example callback publishes a status/count using a C11 release/acquire atomic flag; the foreground consumes it through `example_uart_take_tx_result()` or `example_uart_take_rx_result()`. The example requires lock-free atomic bool, asserted in `async.c`, rather than assuming `volatile` synchronizes foreground and ISR code.

The application is the single foreground owner of each context. TX and RX may run concurrently, with one active transfer per direction. The example also requires consuming a direction's previous result before starting its next transfer, so results cannot be silently overwritten. No RTOS or event queue is required.

After opening an interrupt context, use `example_uart_start_write()` / `example_uart_start_read()` and return to other work. A foreground step can inspect progress without waiting:

```c
/* port was initialized successfully; persistent buffers remain alive. */
example_uart_result_t result;
if (example_uart_take_rx_result(port, &result)) {
    /* result.status reports completion/error; result.transferred is valid.
     * The RX buffer may now be inspected and a new receive submitted. */
}
```

The start calls have no hidden deadline service. The application tracks its own deadline and calls abort if needed. RX is an exact-length operation: it completes after the requested bytes, error, or cancellation. Receive-to-idle, circular buffering, and continuous reception need their own contracts and are not implied here. Data arriving before RX is armed or between receives is not promised to be buffered.

## DMA composition

On STM32, combine [dma.c](dma.c), [dma.h](dma.h), [async.c](async.c), and [../dma/channel.c](../dma/channel.c) to attach external `DMA1`/`DMA2` channels. On Nordic nRF54LM20A, `UARTE` has built-in EasyDMA: use [interrupt.c](interrupt.c) (or `EMBAC_UART_MODE_DMA` without `with_tx_dma`/`with_rx_dma`), and ensure transfer buffers reside in Data RAM (`0x20000000`–`0x20080000`).

The STM32 example explicitly creates two independent DMA channels through their configuration API. UART configuration then attaches them:

```c
embac_uart_config_t config = example_uart_config(settings);
embac_uart_with_mode(&config, EMBAC_UART_MODE_DMA);
embac_uart_with_interrupt_priority(&config, settings->interrupt_priority);
embac_uart_with_tx_dma(&config, &context->tx_dma);
embac_uart_with_rx_dma(&config, &context->rx_dma);
```

The DMA API owns channel allocation, arbitration priority, and DMA interrupt dispatch. The UART backend binds requests and programs transfer direction, UART register address, byte widths for this 8N1 example, and memory increment behavior. Device metadata validates channel/request compatibility. While attached, channels are exclusively bound to that UART. Applications do not separately start DMA on them.

Reads and writes are the same `example_uart_start_read/write(&context->async, ...)` used for interrupt mode, with the same result polling. This keeps the foreground interface independent of how bytes move.

DMA completion can mean only that the last byte reached the UART data register. The UART backend must wait for transmission-complete before publishing TX success. UART interrupts are therefore still required for TX completion and errors alongside DMA interrupts. ST's own implementation similarly hands normal DMA TX completion over to the UART's transmission-complete interrupt. [ST UART driver](https://github.com/STMicroelectronics/stm32g4xx-hal-driver/blob/master/Src/stm32g4xx_hal_uart.c)

DMA buffers must be in accessible memory with device-required alignment/coherency. The backend must perform or validate required cache maintenance and reject unsupported buffers/configurations. TX data must not be modified and RX data must not be accessed until the terminal callback/result, or until a successful abort has quiesced all activity.

## Interrupt-vector integration

The selected device/BSP installs vector forwarding before transfers start. Generic examples deliberately do not name a particular MCU's IRQ vectors.

| Interrupt source | Forwarding hook |
| --- | --- |
| Selected UART, interrupt mode (and nRF EasyDMA) | `example_uart_irq(port)` → `embac_uart_on_irq()` |
| Selected UART, STM32 external DMA mode | `example_uart_irq(&context->async)` → `embac_uart_on_irq()` |
| Selected STM32 TX DMA channel | `example_uart_tx_dma_irq(context)` → `embac_dma_channel_on_irq()` |
| Selected STM32 RX DMA channel | `example_uart_rx_dma_irq(context)` → `embac_dma_channel_on_irq()` |

For a shared vector, dispatch all relevant live instances. Driver initialization/deinitialization must enable/disable its sources and maintain live routing without removing another instance's handler.

## Lifetimes and cleanup

Zero-initialize example contexts before first open and keep their addresses stable. The UART, callbacks, user context, buffers, clock tree, and any DMA channels must remain valid while transfers can use them. After completion, the backend has released its borrow of the transfer buffer. The driver must not access that buffer again.

`embac_uart_abort(uart, timeout_ms)` cancels both directions and quiesces hardware/callbacks. On success, any outstanding terminal callbacks have finished, no further callbacks for those transfers will run, and buffers can be reused. If it fails, retain the context, buffers, and dependencies and retry recovery. Calling `deinit()` directly while a transfer is active must report busy.

The example close operation checks abort before deinitializing UART. DMA cleanup then releases RX and TX channels. Partial initialization failures release only successfully initialized handles; if cleanup fails, flags retain which resources are still owned so the caller can retry close without losing their storage. A cleanup failure takes precedence over the original initialization failure.
