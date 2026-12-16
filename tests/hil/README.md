# Hardware-in-the-Loop (HIL) tests

On-target validation firmware for real silicon.

## Zero-wire suite (`embac_hil_nrf54lm20.elf`)

Runs without any external jumper wires and validates:
- **Test 0:** Clocks (`EMBAC_CLOCKS`) and monotonic SysTick progression
- **Test 1:** Cooperative `embac_loop`, 20 ms `embac_timer`, and `embac_pm` (`WFI` wake)
- **Test 2:** Tokenized binary logger (`embac_log` + `.embac_log` ELF section)
- **Test 3:** Freestanding CLI shell (`embac_shell`)
- **Test 4:** GPIO output build/write/deinit on `HIL_LED_PIN`
- **Test 5:** Warm-reset panic recovery (`embac_panic()` → `SYSRESETREQ` → `embac_panic_valid()` + `embac_panic_read_page()` on reboot)

Results are published into `g_embac_hil_report` in RAM (`status == 2` means all passed, `pass_mask == 0x3f` for tests 0–5), and the board LED blinks slowly (1 Hz) on PASS or rapidly on FAIL.

## Build

```sh
cmake --preset nrf54lm20
cmake --build --preset nrf54lm20 --target embac_hil_nrf54lm20
```
