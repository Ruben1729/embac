# Flash / RRAM storage

See the [common configuration convention](../README.md). [storage.c](storage.c) opens the selected non-volatile storage partition, queries geometry via `embac_flash_info()`, and erases/writes aligned blocks. For structured settings with wear leveling, see [services/kv_settings.c](../services/kv_settings.c).

Implemented on nRF54LM20A (`EMBAC_RRAM`, 16 KiB user partition); STM32 currently returns `EMBAC_ERROR_UNSUPPORTED`.
