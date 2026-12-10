#!/usr/bin/env python3
"""
make_test_images.py: make deliberately DAMAGED copies of good slot images,
to test that the bootloader refuses them.

Usage (run it from the project folder):

    python make_test_images.py
        finds the newest slot_a_v*.bin in "SLOT A" and the newest
        slot_b_v*.bin in "SLOT B", and does both

    python make_test_images.py "SLOT B/slot_b_v2.bin"
        uses exactly the file(s) you name

The slot is read from the image's OWN header (its link address), so there is no
slot option and the file name does not matter.

For each good image it writes three damaged copies next to it:
    slot_a_bad_version.bin    header_version byte flipped   -> 2 PA4 blinks
    slot_a_bad_header.bin     a byte of fw_size flipped     -> 3 PA4 blinks
    slot_a_bad_firmware.bin   one firmware byte flipped     -> 6 PA4 blinks
(and the same three with slot_b_ for slot B).

The good images are never changed.
"""
import glob
import os
import struct
import sys

HEADER_MAGIC = 0x41423031      # must match slot_header.h

# firmware link address (read from the header) -> (slot letter, address to flash the image at)
SLOTS = {
    0x08004A00: ("A", 0x08004800),
    0x0800A600: ("B", 0x0800A400),
}

# (name part, byte position to damage, what that byte belongs to, expected PA4 blinks)
TESTS = [
    ("bad_version",  4,    "header_version",                2),
    ("bad_header",   12,   "fw_size (inside the header)",   3),
    ("bad_firmware", 1000, "one byte inside the firmware",  6),
]


def newest(pattern):
    """The most recently modified file that matches the pattern, or None."""
    matches = glob.glob(pattern)
    return max(matches, key=os.path.getmtime) if matches else None


def make_for(path):
    """Write the three damaged copies of one good image. Returns True if done."""
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError as err:
        print(f"SKIPPED {path}: {err}")
        return False

    if len(data) < 1100:
        print(f"SKIPPED {path}: too small to be a slot image")
        return False

    magic, _header_version, link_addr = struct.unpack_from("<3I", data, 0)

    if magic != HEADER_MAGIC:
        print(f"SKIPPED {path}: no slot header at the start "
              "(is this application.bin instead of slot_x_vN.bin?)")
        return False
    if link_addr not in SLOTS:
        print(f"SKIPPED {path}: unknown link address 0x{link_addr:08X}")
        return False

    slot, flash_at = SLOTS[link_addr]
    folder = os.path.dirname(os.path.abspath(path))

    print(f"\nSlot {slot}: {path}")
    for part, index, what, blinks in TESTS:
        bad = bytearray(data)
        bad[index] ^= 0xFF                      # flip all 8 bits of ONE byte
        name = f"slot_{slot.lower()}_{part}.bin"
        with open(os.path.join(folder, name), "wb") as f:
            f.write(bad)
        print(f"  {name:26} byte {index:4} ({what}) -> expect {blinks} PA4 blinks")

    print(f"  flash any of these at 0x{flash_at:08X}  (slot {slot} start)")
    return True


def main():
    paths = sys.argv[1:]

    if not paths:                               # no arguments: look in both slot folders
        for slot in ("A", "B"):
            found = newest(os.path.join(f"SLOT {slot}", f"slot_{slot.lower()}_v*.bin"))
            if found:
                paths.append(found)
            else:
                print(f'No slot_{slot.lower()}_v*.bin found in "SLOT {slot}" '
                      "(run this from the project folder, after make_image.py)")

    if not paths:
        sys.exit("Nothing to do.")

    done = sum(1 for p in paths if make_for(p))
    print(f"\nDone: {done} image(s) processed.")


if __name__ == "__main__":
    main()