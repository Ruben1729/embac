# DMA channels

See the [common configuration convention](../README.md). [channel.c](channel.c) configures an independent DMA channel. [channel.h](channel.h) declares the example helper used by the UART composition.

A channel has an instance, arbitration priority, and interrupt priority. It is claimed through `stmini_dma_channel_build()`. The UART then borrows channels through `stmini_uart_with_tx_dma()` and `stmini_uart_with_rx_dma()`; UART's backend selects the request, direction, data widths, addresses, and increment behavior for each transfer. Application code does not write the UART data-register address into DMA configuration.

UART construction must validate that the TX/RX channels are distinct and can route the selected instance's requests. Device-specific fixed-channel, stream, or request-multiplexer details belong in backend/device metadata. A bound channel is unavailable to another peripheral or direct transfer until its owner releases it.

The [UART DMA example](../uart/dma.c) creates both channels, attaches them, handles partial initialization failures, and tears down UART before DMA. Its DMA vector hooks call `stmini_dma_channel_on_irq()`; its UART vector also needs service for errors and final TX completion. A DMA interrupt is a hardware event, not automatically a completed UART transmission.

This first channel API covers peripheral composition, not standalone memory-to-memory transfers or circular streaming. Shared-vector dispatch must service every participating channel without one overwriting another's handler.
