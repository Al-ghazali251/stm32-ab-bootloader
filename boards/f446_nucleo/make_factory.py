#!/usr/bin/env python3
"""
make_factory.py (Nucleo-F446RE): glue bootloader + slot A image + slot B image
into ONE file that starts at 0x08000000 (the very beginning of flash).

    python make_factory.py build/bootloader.bin build/slot_a_v1.bin build/slot_b_v1.bin

Result: build/factory.bin (0x60000 bytes). Drag it onto the NODE_F446RE drive
that appears when the Nucleo is plugged in, and the board holds all three parts.
The gaps are filled with 0xFF (erased flash), so the boot info stays "empty" and
a brand new board starts in slot A, as designed.
"""
import os
import struct
import sys

BL_ADDR, BL_MAX = 0x08000000, 0x8000           # bootloader area: 32 KB
SLOT_ADDR = {"A": 0x08020000, "B": 0x08040000}
BASE = 0x08000000
MAGIC = 0x41423031


def read(path):
    with open(path, "rb") as f:
        return f.read()


def slot_of(image, name):
    magic, _ver, link = struct.unpack_from("<3I", image, 0)
    if magic != MAGIC:
        sys.exit(f"ERROR: {name} has no slot header (use the slot_x_vN.bin from make_image.py)")
    for letter, addr in SLOT_ADDR.items():
        if link == addr + 0x200:
            return letter
    sys.exit(f"ERROR: {name} has an unknown link address 0x{link:08X}")


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    bl, img1, img2 = (read(p) for p in sys.argv[1:4])
    if len(bl) > BL_MAX:
        sys.exit(f"ERROR: bootloader is {len(bl)} bytes, the area holds {BL_MAX}")

    slots = {slot_of(img1, sys.argv[2]): img1, slot_of(img2, sys.argv[3]): img2}
    if sorted(slots) != ["A", "B"]:
        sys.exit("ERROR: give one image for slot A and one for slot B")

    out = bytearray(b"\xFF" * (0x60000))
    out[0:len(bl)] = bl
    for letter, img in slots.items():
        off = SLOT_ADDR[letter] - BASE
        if len(img) > 0x20000:
            sys.exit(f"ERROR: slot {letter} image is too big")
        out[off:off + len(img)] = img

    path = os.path.join(os.path.dirname(os.path.abspath(sys.argv[1])), "factory.bin")
    with open(path, "wb") as f:
        f.write(out)
    print(f"bootloader : {len(bl)} bytes at 0x08000000")
    print(f"slot A     : {len(slots['A'])} bytes at 0x08020000")
    print(f"slot B     : {len(slots['B'])} bytes at 0x08040000")
    print(f"written    : {path} ({len(out)} bytes)")


if __name__ == "__main__":
    main()
