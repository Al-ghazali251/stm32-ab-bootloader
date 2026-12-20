#!/usr/bin/env python3
"""
make_image.py (Nucleo-F446RE): build a slot image (512-byte header + firmware) from a firmware .bin

The header layout must match slot_header.h in the bootloader:
    +0x00 magic           0x41423031 ("AB01")
    +0x04 header_version  1
    +0x08 link_addr       address the firmware was built to run at
    +0x0C fw_size         firmware size in bytes
    +0x10 fw_crc          CRC-32 of the firmware bytes
    +0x14 fw_version      firmware version number
    +0x18 header_crc      CRC-32 of the six words above
    +0x1C ... +0x1FF      0xFF (reserved)

Usage:
    python make_image.py --slot A --version 1 build/app_slot_a.bin
    python make_image.py --slot B --version 1 build/app_slot_b.bin

It only READS the .bin and writes a NEW file next to it (slot_a_v1.bin).
"""
import argparse
import os
import struct
import sys
import zlib

# ---- must match flash_layout.h and slot_header.h ---------------------------
HEADER_SIZE      = 512
SLOT_HDR_MAGIC   = 0x41423031
SLOT_HDR_VERSION = 1
FW_MAX_SIZE      = 128 * 1024 - 512          # SLOT_FW_MAX_SIZE = 130560 bytes

SLOT_FW_ADDR = {"A": 0x08020200, "B": 0x08040200}   # where the firmware runs
SLOT_ADDR    = {"A": 0x08020000, "B": 0x08040000}   # where the whole image is flashed
# ----------------------------------------------------------------------------


def crc32(data):
    """Same CRC-32 as the bootloader (zlib / Ethernet CRC-32)."""
    return zlib.crc32(data) & 0xFFFFFFFF


def check_firmware(fw, slot):
    """Stop early if the .bin does not look like firmware for this slot."""
    link_addr = SLOT_FW_ADDR[slot]

    if len(fw) < 8:
        sys.exit("ERROR: the file is too small to be firmware")
    if len(fw) > FW_MAX_SIZE:
        sys.exit(f"ERROR: firmware is {len(fw)} bytes, the slot holds at most {FW_MAX_SIZE}")

    sp, reset = struct.unpack_from("<II", fw, 0)

    if (sp & 0xFFFC0000) != 0x20000000:
        sys.exit(f"ERROR: word 0 (stack pointer) is 0x{sp:08X}, expected 0x2000xxxx. "
                 "Is this the right .bin file?")
    if (reset & 1) == 0:
        sys.exit(f"ERROR: word 1 (reset handler) is 0x{reset:08X}, it should be odd")
    if not (link_addr <= reset < link_addr + FW_MAX_SIZE):
        sys.exit(f"ERROR: the reset handler 0x{reset:08X} is NOT inside slot {slot} "
                 f"(0x{link_addr:08X} .. 0x{link_addr + FW_MAX_SIZE - 1:08X}). "
                 "This firmware was built for a different slot.")
    return sp, reset


def build_image(fw, slot, fw_version):
    """Return header (512 bytes) + firmware."""
    first_six = struct.pack(
        "<6I",
        SLOT_HDR_MAGIC,
        SLOT_HDR_VERSION,
        SLOT_FW_ADDR[slot],
        len(fw),
        crc32(fw),
        fw_version,
    )
    header_crc = crc32(first_six)
    header = first_six + struct.pack("<I", header_crc)
    header += b"\xFF" * (HEADER_SIZE - len(header))      # reserved = 0xFF
    return header + fw


def verify_image(image, slot):
    """Read the image back the way the bootloader will, and check everything."""
    magic, hdr_ver, link_addr, fw_size, fw_crc, fw_version, header_crc = \
        struct.unpack_from("<7I", image, 0)

    assert magic == SLOT_HDR_MAGIC,              "magic is wrong"
    assert hdr_ver == SLOT_HDR_VERSION,          "header version is wrong"
    assert link_addr == SLOT_FW_ADDR[slot],      "link address is wrong"
    assert header_crc == crc32(image[:24]),      "header CRC does not match"
    assert fw_size == len(image) - HEADER_SIZE,  "size does not match the file"
    assert fw_crc == crc32(image[HEADER_SIZE:]), "firmware CRC does not match"
    assert image[28:HEADER_SIZE] == b"\xFF" * (HEADER_SIZE - 28), "reserved bytes are not 0xFF"

    return fw_size, fw_crc, fw_version, header_crc


def main():
    parser = argparse.ArgumentParser(description="Build a slot image from a firmware .bin")
    parser.add_argument("firmware", help="the firmware .bin (for example 'SLOT A/application.bin')")
    parser.add_argument("--slot", required=True, type=str.upper, choices=["A", "B"],
                        help="which slot this firmware was built for")
    parser.add_argument("--version", required=True, type=int,
                        help="firmware version number (for example 1)")
    parser.add_argument("-o", "--output", help="output file (default: next to the input)")
    args = parser.parse_args()

    with open(args.firmware, "rb") as f:
        fw = f.read()

    check_firmware(fw, args.slot)
    image = build_image(fw, args.slot, args.version)
    fw_size, fw_crc, fw_version, header_crc = verify_image(image, args.slot)

    out_path = args.output
    if not out_path:
        folder = os.path.dirname(os.path.abspath(args.firmware))
        out_path = os.path.join(folder, f"slot_{args.slot.lower()}_v{args.version}.bin")

    with open(out_path, "wb") as f:
        f.write(image)

    print(f"slot                : {args.slot}")
    print(f"link address        : 0x{SLOT_FW_ADDR[args.slot]:08X}")
    print(f"firmware size       : {fw_size} bytes (0x{fw_size:X})")
    print(f"firmware CRC32      : 0x{fw_crc:08X}")
    print(f"firmware version    : {fw_version}")
    print(f"header CRC32        : 0x{header_crc:08X}")
    print(f"image size          : {len(image)} bytes (512 header + {fw_size} firmware)")
    print(f"written to          : {out_path}")
    print(f"flash this file at  : 0x{SLOT_ADDR[args.slot]:08X}")
    print("self-check          : OK (the image reads back correctly)")


if __name__ == "__main__":
    main()