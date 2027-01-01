#!/usr/bin/env python3
"""Checks that dragging a firmware .uf2 onto the RP2350 drive leaves the settings and the custom equations alone.

An address past the Pico 2's 4 MB wraps around, and the boot ROM erases the whole 4 KB sector each block is in."""
import struct
import sys

FLASH, SECTOR = 4 * 1024 * 1024, 4096
KEEP = {"the custom equations": (1024 * 1024, 1024 * 1024 + 128 * 1024), "the settings": (FLASH - SECTOR, FLASH)}

data = open(sys.argv[1], "rb").read()
for at in range(0, len(data), 512):
    address = struct.unpack_from("<I", data, at + 12)[0]
    start = (address - 0x10000000) % FLASH // SECTOR * SECTOR
    for what, (lo, hi) in KEEP.items():
        if lo <= start < hi:
            sys.exit(f"{sys.argv[1]}: the block for 0x{address:08x} would erase {what}")
print(f"{sys.argv[1]}: leaves the settings and custom equations alone")
