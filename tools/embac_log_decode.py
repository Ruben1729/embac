#!/usr/bin/env python3
"""Decode embac_log binary frames using format strings from an ELF (.embac_log) or text list."""
import argparse
from pathlib import Path
import struct
import sys

LEVELS = {0: "ERR", 1: "WRN", 2: "INF", 3: "DBG"}


def fnv1a_32(text: str) -> int:
    h = 2166136261
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def load_elf_strings(elf_path: Path) -> dict[int, str]:
    data = elf_path.read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise ValueError("Only 32-bit little-endian ELF files are supported")
    e_shoff = struct.unpack_from("<I", data, 32)[0]
    e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHH", data, 46)
    shstr_off = struct.unpack_from("<I", data, e_shoff + e_shstrndx * e_shentsize + 16)[0]
    tokens: dict[int, str] = {}
    for i in range(e_shnum):
        off = e_shoff + i * e_shentsize
        sh_name, _, _, _, sh_offset, sh_size = struct.unpack_from("<IIIIII", data, off)
        end = data.index(b"\x00", shstr_off + sh_name)
        name = data[shstr_off + sh_name : end].decode("ascii", errors="ignore")
        if name == ".embac_log":
            blob = data[sh_offset : sh_offset + sh_size]
            for raw in blob.split(b"\x00"):
                if raw:
                    s = raw.decode("utf-8", errors="replace")
                    tokens[fnv1a_32(s)] = s
    return tokens


def decode_stream(blob: bytes, tokens: dict[int, str]) -> list[str]:
    out = []
    i = 0
    n = len(blob)
    while i + 6 <= n:
        if blob[i] != 0xA5:
            i += 1
            continue
        hdr = blob[i + 1]
        lvl = (hdr >> 4) & 0xF
        argc = hdr & 0xF
        token = struct.unpack_from("<I", blob, i + 2)[0]
        i += 6
        args = []
        for _ in range(argc):
            if i >= n:
                break
            t = blob[i]
            i += 1
            if t == 1:
                args.append(struct.unpack_from("<I", blob, i)[0])
                i += 4
            elif t == 2:
                args.append(struct.unpack_from("<i", blob, i)[0])
                i += 4
            elif t in (3, 4):
                args.append(struct.unpack_from("<Q", blob, i)[0])
                i += 8
        fmt = tokens.get(token, f"<token 0x{token:08x}>")
        try:
            msg = fmt % tuple(args) if args and "%" in fmt else fmt
        except Exception:
            msg = f"{fmt} args={args}"
        out.append(f"[{LEVELS.get(lvl, '?')}] {msg}")
    return out


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--elf", type=Path, help="ELF file containing .embac_log section")
    p.add_argument("--strings", type=Path, help="Optional newline-separated string dictionary")
    p.add_argument("input", type=Path, help="Binary log dump file")
    ns = p.parse_args()
    tokens: dict[int, str] = {}
    if ns.elf:
        tokens.update(load_elf_strings(ns.elf))
    if ns.strings:
        for line in ns.strings.read_text(encoding="utf-8").splitlines():
            if line:
                tokens[fnv1a_32(line)] = line
    for line in decode_stream(ns.input.read_bytes(), tokens):
        print(line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
