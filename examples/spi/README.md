# SPI controller

See the [common configuration convention](../README.md). [controller.c](controller.c) configures a caller-selected SPI controller with SCK/MOSI/MISO pins, clock tree, frequency, SPI mode (0–3), and MSB-first bit order, then runs a full-duplex transfer.

On nRF54LM20A (`SPIM00`/`20`/`21`/`22`/`30`), EasyDMA buffers must reside in Data RAM and hardware slots shared with `UARTE`/`TWIM` are mutually exclusive. On STM32 devices, `embac_spi_controller_build()` currently returns `EMBAC_ERROR_UNSUPPORTED`.
