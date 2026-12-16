# Cooperative runtime (`embac::runtime`)

See the [common configuration convention](../README.md).

- [app_loop.c](app_loop.c): wires together `embac_pm_t`, `embac_loop_t`, and `embac_timer_queue_t` with caller-owned static storage and zero heap allocation. `example_runtime_step()` polls timers, drains queued callbacks, and invokes `embac_pm_idle()` when idle.
- [tokenized_log.c](tokenized_log.c): initializes `embac_log_t` with a caller-owned ring buffer and sink callback, emits tokenized frames via `EMBAC_LOG2()`, and flushes binary bytes to the sink (UART/RTT). Decode captured frames on the host with `python tools/embac_log_decode.py --elf <firmware.elf> <dump.bin>`.
- [panic_handler.c](panic_handler.c): includes a complete `main()` showing full startup setup — installing a time source and logger, configuring `embac_panic` linker bounds and policy hook, checking/reading/clearing any warm-reset panic record on boot (`embac_panic_read_page()`), building clocks, and explicitly throwing a panic (`embac_panic()`) that commits the record and restarts the MCU via `SYSRESETREQ`.
