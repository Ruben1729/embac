# Watchdog timer

See the [common configuration convention](../README.md). [watchdog.c](watchdog.c) starts a hardware watchdog with a caller-selected timeout and feeds it periodically via `embac_wdt_feed()`.

Implemented on nRF54LM20A (`WDT30`); STM32 currently returns `EMBAC_ERROR_UNSUPPORTED`.
