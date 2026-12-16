#!/usr/bin/env python3
"""Automated PCA10184 (nRF54LM20 DK) HIL runner and tokenized embac_log decoder.

Performs read-only probe detection via `nrfutil device list`, optionally flashes
and resets the target (`--flash`), polls `g_embac_hil_report` over SWD across
the 3-boot panic + WDT30 sequence, queries the VCOM shell (`ping`, `status`,
`logdump`), and decodes raw 0xA5 binary log frames against `.embac_log` in the ELF.
"""
from __future__ import annotations

import argparse
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
import embac_log_decode  # noqa: E402

EMBAC_HIL_MAGIC = 0x4548494C
EMBAC_HIL_PASSED = 2
EMBAC_HIL_FAILED = 3

TEST_NAMES = {
    0: "64 MHz internal clock + GRTC 1 MHz monotonic ms",
    1: "32 MHz HFXO + 128 MHz PLL lock & benchmark",
    2: "WFI sleep + GRTC_0_IRQn wakeup (embac_pm + embac_timer)",
    3: "Tokenized embac_log emit, level filter, ring wrap",
    4: "Freestanding embac_shell dispatch, backspace, help",
    5: "Zero-wire GPIO open-drain + pull-up pad readback",
    6: "Zero-wire GPIOTE20 (embac_exti) real NVIC IRQ",
    7: "SPIM00 @ 1 MHz MX25R6435F NOR flash JEDEC ID",
    8: "PWM20 EasyDMA waveform generation",
    9: "14-bit SAADC internal VDD conversion",
    10: "Physical RRAMC + embac_kv persistence across warm & WDT resets",
    11: "Real UDF #0 UsageFault + dirty FPU -> panic -> SYSRESETREQ",
    12: "Physical 32.768 kHz LFXO crystal lock + P0.00/P0.01 reservation",
    13: "SPIM00 @ 32 MHz high-speed NOR flash JEDEC + 64B Fast Read",
    14: "WDT30 hardware watchdog feed survival + DOG0 hardware reset",
    15: "Bare-metal CRACEN TRNG + 2.4 GHz NRF_RADIO BLE 1M advertiser",
    16: "Wired UARTE21 timeout, 1 Mbps DMA+EvenParity+2Stop, mid-flight abort",
    17: "Wired TWIM21 <-> TWIS22 400 kHz DMA, overflow IRQ+canary, real NACK",
    18: "Wired SPIM21 Modes 0..3, 8 MHz 128B DMA+canaries, LSB_FIRST",
    19: "Wired GPIO -> GPIOTE20 exact Rising/Falling/Both IRQs + timeout",
    20: "Wired PWM20 1 kHz vs 4 kHz scaling + 0% duty quiescence",
    21: "Wired GPIO -> SAADC AIN4 8/10/12/14-bit resolution scaling",
    22: "Wired concurrent 5-engine EasyDMA + 4-IRQ nested preemption storm",
}


def find_elf_symbol(elf_path: Path, symbol_name: str) -> int:
    data = elf_path.read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError(f"{elf_path}: expected 32-bit little-endian ELF")
    e_shoff = struct.unpack_from("<I", data, 32)[0]
    e_shentsize, e_shnum, _ = struct.unpack_from("<HHH", data, 46)
    sections = []
    for idx in range(e_shnum):
        off = e_shoff + idx * e_shentsize
        sections.append(struct.unpack_from("<IIIIIIIIII", data, off))
    for sh in sections:
        sh_type, sh_offset, sh_size, sh_link, sh_entsize = (
            sh[1],
            sh[4],
            sh[5],
            sh[6],
            sh[9],
        )
        if sh_type != 2 or sh_entsize == 0:  # SHT_SYMTAB
            continue
        str_sh = sections[sh_link]
        strtab = data[str_sh[4] : str_sh[4] + str_sh[5]]
        for pos in range(sh_offset, sh_offset + sh_size, sh_entsize):
            st_name, st_value = struct.unpack_from("<II", data, pos)
            end = strtab.index(b"\x00", st_name)
            name = strtab[st_name:end].decode("ascii", errors="ignore")
            if name == symbol_name:
                return st_value
    raise KeyError(f"Symbol {symbol_name!r} not found in {elf_path}")


def run_nrfutil(args: list[str]) -> str:
    proc = subprocess.run(
        ["nrfutil", *args],
        capture_output=True,
        text=True,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"nrfutil {' '.join(args)} failed ({proc.returncode}):\n"
            f"{proc.stdout}\n{proc.stderr}"
        )
    return proc.stdout


def detect_probe(serial: str) -> None:
    out = run_nrfutil(["device", "list"])
    if serial not in out:
        raise RuntimeError(
            f"Probe serial {serial} not detected by `nrfutil device list`:\n{out}"
        )


def read_swd_words(serial: str, address: int, word_count: int) -> list[int]:
    out = run_nrfutil(
        [
            "device",
            "read",
            "--direct",
            "--serial-number",
            serial,
            "--address",
            f"0x{address:08X}",
            "--bytes",
            str(word_count * 4),
        ]
    )
    # Match lines like `0x20000410: 4548494C 00000002 ... |...|`
    raw_bytes = bytearray()
    for line in out.splitlines():
        m = re.match(r"^\s*0x[0-9A-Fa-f]+:\s+([0-9A-Fa-f ]+?)(?:\|.*)?$", line)
        if not m:
            continue
        for tok in m.group(1).split():
            if len(tok) == 8:
                # nrfutil device read prints 32-bit little-endian words as hex u32
                raw_bytes.extend(struct.pack("<I", int(tok, 16)))
            elif len(tok) == 2:
                raw_bytes.append(int(tok, 16))
    if len(raw_bytes) < word_count * 4:
        raise RuntimeError(f"Unexpected `nrfutil device read` output:\n{out}")
    return list(struct.unpack_from(f"<{word_count}I", raw_bytes, 0))


def vcom_exchange(port_name: str, commands: bytes, wait_s: float = 0.45) -> str:
    if os.name != "nt":
        raise RuntimeError("Built-in Win32 VCOM client requires Windows")

    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)

    class DCB(ctypes.Structure):
        _fields_ = [
            ("DCBlength", wintypes.DWORD),
            ("BaudRate", wintypes.DWORD),
            ("flags", wintypes.DWORD),
            ("wReserved", wintypes.WORD),
            ("XonLim", wintypes.WORD),
            ("XoffLim", wintypes.WORD),
            ("ByteSize", wintypes.BYTE),
            ("Parity", wintypes.BYTE),
            ("StopBits", wintypes.BYTE),
            ("XonChar", ctypes.c_char),
            ("XoffChar", ctypes.c_char),
            ("ErrorChar", ctypes.c_char),
            ("EofChar", ctypes.c_char),
            ("EvtChar", ctypes.c_char),
            ("wReserved1", wintypes.WORD),
        ]

    class COMMTIMEOUTS(ctypes.Structure):
        _fields_ = [
            ("ReadIntervalTimeout", wintypes.DWORD),
            ("ReadTotalTimeoutMultiplier", wintypes.DWORD),
            ("ReadTotalTimeoutConstant", wintypes.DWORD),
            ("WriteTotalTimeoutMultiplier", wintypes.DWORD),
            ("WriteTotalTimeoutConstant", wintypes.DWORD),
        ]

    kernel32.CreateFileW.restype = wintypes.HANDLE
    kernel32.CreateFileW.argtypes = [
        wintypes.LPCWSTR,
        wintypes.DWORD,
        wintypes.DWORD,
        ctypes.c_void_p,
        wintypes.DWORD,
        wintypes.DWORD,
        wintypes.HANDLE,
    ]
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]

    invalid = wintypes.HANDLE(-1).value
    handle = kernel32.CreateFileW(
        f"\\\\.\\{port_name}",
        0x80000000 | 0x40000000,
        0,
        None,
        3,
        0,
        None,
    )
    if handle is None or handle == invalid:
        raise RuntimeError(
            f"Failed to open {port_name} (Win32 error {ctypes.get_last_error()})"
        )
    try:
        dcb = DCB()
        dcb.DCBlength = ctypes.sizeof(DCB)
        kernel32.GetCommState(handle, ctypes.byref(dcb))
        dcb.BaudRate = 115200
        dcb.ByteSize = 8
        dcb.Parity = 0
        dcb.StopBits = 0
        dcb.flags = 0x00001011  # fBinary | DTR_CONTROL_ENABLE | RTS_CONTROL_ENABLE
        kernel32.SetCommState(handle, ctypes.byref(dcb))

        timeouts = COMMTIMEOUTS(30, 0, 120, 0, 150)
        kernel32.SetCommTimeouts(handle, ctypes.byref(timeouts))
        kernel32.EscapeCommFunction(handle, 5)  # SETDTR
        kernel32.EscapeCommFunction(handle, 3)  # SETRTS
        time.sleep(0.05)

        buf = ctypes.create_string_buffer(512)
        read_n = wintypes.DWORD(0)
        while kernel32.ReadFile(handle, buf, 512, ctypes.byref(read_n), None):
            if read_n.value == 0:
                break

        written = wintypes.DWORD(0)
        for ch in commands:
            b = bytes([ch])
            kernel32.WriteFile(handle, b, 1, ctypes.byref(written), None)
            time.sleep(0.004)

        time.sleep(wait_s)
        rx = bytearray()
        for _ in range(16):
            read_n = wintypes.DWORD(0)
            ok = kernel32.ReadFile(handle, buf, 512, ctypes.byref(read_n), None)
            if ok and read_n.value > 0:
                rx.extend(buf.raw[: read_n.value])
            else:
                break
        return rx.decode("ascii", errors="replace")
    finally:
        kernel32.CloseHandle(handle)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--elf",
        type=Path,
        default=Path("build/nrf54lm20/embac_hil_nrf54lm20.elf"),
        help="Path to HIL ELF image",
    )
    parser.add_argument(
        "--serial",
        default="1051800142",
        help="J-Link / nRF54LM20 DK serial number",
    )
    parser.add_argument(
        "--port",
        default="COM7",
        help="VCOM serial port (pass empty string to skip VCOM)",
    )
    parser.add_argument(
        "--flash",
        action="store_true",
        help="Program and reset the target before collecting HIL results",
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=10.0,
        help="Seconds to wait for 3-boot HIL completion",
    )
    ns = parser.parse_args()

    if not ns.elf.is_file():
        print(f"ERROR: ELF not found: {ns.elf}", file=sys.stderr)
        return 2

    report_addr = find_elf_symbol(ns.elf, "g_embac_hil_report")
    tokens = embac_log_decode.load_elf_strings(ns.elf)
    print(
        f"[run_hil] ELF={ns.elf} g_embac_hil_report=0x{report_addr:08X} "
        f".embac_log_strings={len(tokens)}"
    )

    detect_probe(ns.serial)
    print(f"[run_hil] Detected probe serial {ns.serial}")

    if ns.flash:
        print(f"[run_hil] Programming {ns.elf} (ERASE_RANGES_TOUCHED_BY_FIRMWARE)...")
        run_nrfutil(
            [
                "device",
                "program",
                "--firmware",
                str(ns.elf),
                "--serial-number",
                ns.serial,
                "--options",
                "chip_erase_mode=ERASE_RANGES_TOUCHED_BY_FIRMWARE",
            ]
        )
        run_nrfutil(["device", "reset", "--serial-number", ns.serial])
        time.sleep(1.5)

    deadline = time.monotonic() + ns.timeout
    words: list[int] = [0] * 9
    while time.monotonic() < deadline:
        words = read_swd_words(ns.serial, report_addr, 9)
        magic, status = words[0], words[1]
        if magic == EMBAC_HIL_MAGIC and status in (EMBAC_HIL_PASSED, EMBAC_HIL_FAILED):
            break
        time.sleep(0.35)

    (
        magic,
        status,
        total,
        passed,
        failed,
        pass_mask,
        fail_mask,
        first_fail_test,
        first_fail_code,
    ) = words

    status_name = {
        0: "RUNNING",
        1: "REBOOTING_FOR_PANIC",
        2: "PASSED",
        3: "FAILED",
        4: "REBOOTING_FOR_WDT",
    }.get(status, f"UNKNOWN({status})")

    print(
        f"[run_hil] SWD report: magic=0x{magic:08X} status={status_name} "
        f"passed={passed}/{total} failed={failed} "
        f"pass_mask=0x{pass_mask:08X} fail_mask=0x{fail_mask:08X}"
    )
    if failed or status != EMBAC_HIL_PASSED:
        print(
            f"[run_hil] FIRST FAILURE: test={first_fail_test} "
            f"({TEST_NAMES.get(first_fail_test, 'unknown')}) "
            f"code=0x{first_fail_code:X} ({first_fail_code})",
            file=sys.stderr,
        )

    for tid in sorted(TEST_NAMES):
        bit = 1 << tid
        if pass_mask & bit:
            print(f"  [PASS] Test {tid:2d}: {TEST_NAMES[tid]}")
        elif fail_mask & bit:
            print(f"  [FAIL] Test {tid:2d}: {TEST_NAMES[tid]}")

    if ns.port:
        rx = vcom_exchange(ns.port, b"\nping\nstatus\nlogdump\n", wait_s=0.55)
        if "pong" not in rx:
            print(f"ERROR: VCOM {ns.port} did not reply `pong`:\n{rx!r}", file=sys.stderr)
            return 1
        status_match = re.search(r"(EMBAC_HIL_DONE [^\r\n]+)", rx)
        if not status_match:
            print(
                f"ERROR: VCOM {ns.port} missing EMBAC_HIL_DONE summary:\n{rx!r}",
                file=sys.stderr,
            )
            return 1
        print(f"[run_hil] VCOM {ns.port}: {status_match.group(1)}")

        hex_match = re.search(r"EMBAC_LOG_HEX\s+([0-9A-Fa-f]+)", rx)
        if not hex_match:
            print(
                f"ERROR: VCOM {ns.port} missing EMBAC_LOG_HEX dump:\n{rx!r}",
                file=sys.stderr,
            )
            return 1
        raw_log = bytes.fromhex(hex_match.group(1))
        decoded = embac_log_decode.decode_stream(raw_log, tokens)
        print(
            f"[run_hil] Decoded {len(decoded)} tokenized embac_log frames "
            f"from {len(raw_log)} raw bytes:"
        )
        for line in decoded:
            print(f"  {line}")
        if not any("HIL suite start" in line for line in decoded) or not any(
            "HIL done passed=" in line for line in decoded
        ):
            print(
                "ERROR: Decoded tokenized log stream incomplete!",
                file=sys.stderr,
            )
            return 1

    return 0 if (magic == EMBAC_HIL_MAGIC and status == EMBAC_HIL_PASSED and failed == 0) else 1


if __name__ == "__main__":
    raise SystemExit(main())
