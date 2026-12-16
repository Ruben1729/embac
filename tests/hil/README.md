# Hardware-in-the-Loop (HIL) tests

On-target bare-metal silicon validation firmware for PCA10184 (`nRF54LM20 DK`).

## 3-Boot Execution Sequence (`embac_hil_nrf54lm20.elf`)

On reset, the firmware executes a self-verifying 3-boot state machine:
1. **Boot 1:** Formats/writes an `embac_kv` CRC32 record into physical on-chip `RRAMC` (`0x001F8000`) and executes a real hardware `UDF #0` UsageFault with dirty FPU registers, triggering `embac_panic_fault_handler` -> `SYSRESETREQ`.
2. **Boot 2:** Verifies the unwound fault record via `embac_panic_read_page()`, starts `WDT30` (40 ms timeout), proves survival across 4 consecutive `embac_wdt_feed()` calls (60 ms total), then stops feeding to trigger a real `WDT30` hardware reset (`NRF_RESET->RESETREAS` `DOG0`).
3. **Boot 3:** Confirms `DOG0` reset and `RRAMC` `embac_kv` persistence across both resets, executes all remaining peripheral tests, snapshots the zero-flash tokenized binary `embac_log` stream, starts continuous 2.4 GHz BLE 1M advertising (`"embac-nrf54"`), and opens an interactive `embac_shell` on VCOM (`COM7`, `115200` 8N1: `ping`, `status`, `logdump`).

## Zero-Wire Suite (Tests 0–15)

Runs on a stock PCA10184 with zero external jumper wires:
- **Test 0:** 64 MHz internal oscillator + 1 MHz `GRTC` (`LFLPRC`) monotonic ms progression
- **Test 1:** 32 MHz `HFXO` + 128 MHz `PLL` lock and timing benchmark vs 64 MHz
- **Test 2:** Real `__WFI()` sleep + `GRTC_0_IRQn` wakeup (`embac_pm` + `embac_timer`)
- **Test 3:** Zero-flash tokenized binary logger (`embac_log` + `.embac_log` ELF section)
- **Test 4:** Freestanding CLI shell (`embac_shell` dispatch, backspace, `help`)
- **Test 5:** Zero-wire GPIO open-drain + internal pull-up pad readback (`P1.04`)
- **Test 6:** Zero-wire `GPIOTE20` (`embac_exti`) real NVIC interrupt (`P1.04`)
- **Test 7:** `SPIM00` @ 1 MHz EasyDMA JEDEC ID (`0xC2 0x28 0x17`) from on-board `MX25R6435F` NOR flash
- **Test 8:** `PWM20` EasyDMA waveform generation (`P1.25`)
- **Test 9:** 14-bit `SAADC` internal `VDD` conversion
- **Test 10:** Physical `RRAMC` + `embac_kv` CRC32 persistence across warm & watchdog resets
- **Test 11:** Real `UDF #0` UsageFault + dirty FPU -> `embac_panic` backtrace -> `SYSRESETREQ`
- **Test 12:** Physical 32.768 kHz `LFXO` crystal lock (`XOSC32KI.INTCAP` trim) + `P0.00`/`P0.01` pin reservation & release
- **Test 13:** `SPIM00` @ full 32 MHz (`PRESCALER=4`, `E0E1` + `GPIOHSPADCTRL` bias, Errata 55/57) NOR flash JEDEC + 64-byte Fast Read EasyDMA stress
- **Test 14:** `WDT30` hardware watchdog feed survival + real `DOG0` hardware reset
- **Test 15:** Bare-metal `CRACEN` hardware TRNG (`embac_bt_random`) + 2.4 GHz `NRF_RADIO` BLE 1M tri-channel advertiser (`2402`/`2426`/`2480` MHz, `"embac-nrf54"`)

## 6-Wire Loopback Suite (Tests 16–22, `-DEMBAC_HIL_LOOPBACK=ON`)

Requires 6 jumper wires on PCA10184 (`P3.00`↔`P3.01`, `P3.02`↔`P3.04`, `P3.03`↔`P3.05`, `P3.06`↔`P1.07`, `P1.04`↔`P1.05`, `P1.13`↔`P1.06`):
- **Test 16:** `UARTE21` RX timeout, 1 Mbps 256-byte async EasyDMA with Even Parity + 2 Stop Bits, and mid-flight RX abort
- **Test 17:** `TWIM21` ↔ `TWIS22` 400 kHz EasyDMA write/read/write_read, RX overflow IRQ + canary check, and real hardware `ANACK`
- **Test 18:** `SPIM21` all 4 SPI modes (0..3), 8 MHz 128-byte EasyDMA with guard canaries, and `LSB_FIRST` hardware bit-reversal
- **Test 19:** `GPIO` → `GPIOTE20` exact Rising, Falling, Both-edge NVIC IRQ counts + idle timeout check
- **Test 20:** `PWM20` → `GPIOTE20` 1 kHz vs 4 kHz frequency scaling + 0% duty quiescence
- **Test 21:** `GPIO` → `SAADC` `AIN4` (`P1.06`) 0 V baseline + 8/10/12/14-bit monotonic resolution scaling
- **Test 22:** Concurrent 5-engine EasyDMA (`PWM20`, `TWIM21`, `TWIS22`, `UARTE20`, `SAADC`) + 4-IRQ nested NVIC preemption storm across priorities 2, 3, and 5

## Build & Run

```sh
cmake -B build/nrf54lm20 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake -DEMBAC_DEVICE=nrf54lm20a -DEMBAC_BUILD_BLUETOOTH=ON -DEMBAC_HIL_LOOPBACK=ON
cmake --build build/nrf54lm20 --target embac_hil_nrf54lm20

# Flash, poll SWD g_embac_hil_report (0x007FFFFF = 23/23 PASS), query VCOM shell,
# and decode raw 0xA5 tokenized embac_log frames against .embac_log in the ELF:
python tools/run_hil.py --flash --serial 1051800142 --port COM7
```
