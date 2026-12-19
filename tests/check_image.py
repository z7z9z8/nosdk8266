"""Compare the sample's ESP8266 ROM image with the ELF produced by PlatformIO."""
import argparse
import re
from functools import reduce
from operator import xor
from pathlib import Path
from struct import unpack_from


def check(path, mode, size_freq):
    binary = path.read_bytes()
    elf = path.with_suffix(".elf").read_bytes()
    assert elf[:6] == b"\x7fELF\x01\x01", "Expected little-endian ELF32"
    entry, phoff = unpack_from("<II", elf, 24)
    link_map = path.with_suffix(".map").read_bytes()
    main = re.search(rb"^\s*(0x[0-9a-fA-F]+)\s+main\s*$", link_map, re.MULTILINE)
    assert main and int(main[1], 16) == entry, "ELF entry must point to main"
    stride, count = unpack_from("<HH", elf, 42)
    expected = {}
    for index in range(count):
        kind, offset, addr, _, size = unpack_from("<5I", elf, phoff + index * stride)
        if kind == 1 and size:  # PT_LOAD with file data, excluding BSS
            expected[addr] = elf[offset:offset + size]

    magic, segments, spi, config, start = unpack_from("<4BI", binary)
    assert magic == 0xE9 and (spi, config) == (mode, size_freq), "Invalid boot header"
    assert segments == len(expected) and start == entry, "ELF header mismatch"
    assert 0x40100000 <= entry < 0x40100000 + len(expected[0x40100000])
    checksum, pos = 0xEF, 8
    for _ in range(segments):
        addr, length = unpack_from("<II", binary, pos)
        pos += 8
        data = binary[pos:pos + length]
        assert addr in (0x40100000, 0x3FFE8000), "Unexpected load address"
        assert length % 4 == 0 and data == expected.pop(addr), "Incorrect segment"
        checksum = reduce(xor, data, checksum)
        pos += length
    assert not expected
    assert binary[pos:] == bytes(15 - pos % 16) + bytes([checksum]), "Invalid footer"
    print(f"{path}: {len(binary)} bytes, entry {start:#x}, checksum {checksum:#x} OK")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path, nargs="?", default=Path(".pio/build"))
    args = parser.parse_args()
    for board, mode, config in (("nodemcuv2", 2, 0x40), ("d1_mini", 2, 0x40),
                                ("esp01_1m", 3, 0x20), ("esp8285", 3, 0x20)):
        check(args.build_dir / board / "firmware.bin", mode, config)
