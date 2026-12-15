# Bluetooth LE peripheral

See the [common configuration convention](../README.md). [peripheral.c](peripheral.c) demonstrates the unified `embac_bt_*` peripheral HAL:

1. Configure `embac_bt_config_t` with `clocks`, local `name`, static random `identity`, `att_mtu`, and connection/subscription callbacks.
2. Call `embac_bt_build()` to bind the selected device's lower-level Bluetooth driver (`stm32wb-ipcc` on STM32WB35 or `nrf54l-sdc` on nRF54LM20A).
3. Register caller-owned GATT services and characteristics at stable addresses via `embac_bt_gatt_service_register()`.
4. Call `embac_bt_enable()` to boot the radio/controller and start connectable advertising with `embac_bt_le_adv_start()`.
5. Poll `embac_bt_poll()` from the foreground loop and send notifications via `embac_bt_gatt_notify()` once subscribed.

No platform `#ifdef`s are required in application code. Enable `EMBAC_BUILD_BLUETOOTH=ON` to compile this example.
