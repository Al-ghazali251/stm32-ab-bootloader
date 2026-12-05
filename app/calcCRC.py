#!/usr/bin/env python3
"""
calcCRC.py: print the size and CRC32 of the application binary.

Usage:   python calcCRC.py Debug/application.bin

It only READS the file. It does not change anything.
"""
import struct
import sys
import zlib

APP_MAX_SIZE = 47 * 1024      # same as APP_MAX_SIZE in flash_layout.h
APP_MAGIC    = 0x4F544131     # same as APP_MAGIC in app_header.h
APP_START    = 0x08004400     # same as APP_START_ADDR in flash_layout.h
FLASH_END    = 0x08010000     # end of the 64 KB flash


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "application.bin"

    with open(path, "rb") as f:
        data = f.read()

    if len(data) < 8:
        sys.exit("ERROR: the file is too small to be an application")

    # The first two 32-bit words of the app are its vector table entries.
    word0, word1 = struct.unpack_from("<II", data, 0)

    if word0 == APP_MAGIC:
        sys.exit("ERROR: the file starts with the magic number, so the header "
                 "was NOT removed. Check the post-build command.")

    sp_ok = (word0 & 0xFFFF0000) == 0x20000000
    rh_ok = (word1 & 1) == 1 and APP_START < word1 < FLASH_END

    print(f"file                  : {path}")
    print(f"word 0 (stack pointer): 0x{word0:08X}   {'OK' if sp_ok else 'WARNING: expected 0x2000xxxx'}")
    print(f"word 1 (reset handler): 0x{word1:08X}   {'OK' if rh_ok else 'WARNING: expected an odd 0x0800xxxx'}")

    size = len(data)
    crc = zlib.crc32(data) & 0xFFFFFFFF

    if size > APP_MAX_SIZE:
        print(f"WARNING: {size} bytes is bigger than APP_MAX_SIZE ({APP_MAX_SIZE})")

    print()
    print(f"size = {size} bytes  (0x{size:X})")
    print(f"crc  = 0x{crc:08X}")
    print()
    print("These two lines go into app_header in the app's main.c (step 3):")
    print(f"    .size    = {size},")
    print(f"    .crc     = 0x{crc:08X},")


if __name__ == "__main__":
    main()