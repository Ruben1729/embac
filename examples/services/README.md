# System services (`embac::services`)

See the [common configuration convention](../README.md).

- [kv_settings.c](kv_settings.c): opens a two-bank wear-leveled `embac_kv_t` store over an `embac_flash_t` partition and saves/loads CRC32-protected `uint32_t` settings without heap allocation.
- [cli_shell.c](cli_shell.c): binds a static command table and caller-owned line buffer to any byte-stream output callback (`UART`, `RTT`, or `BLE`). Typing `help` lists registered commands; `ping` replies `pong`.
