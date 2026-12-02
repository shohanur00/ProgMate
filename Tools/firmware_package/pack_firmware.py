#!/usr/bin/env python3
"""Create a ProgMate PMFW v1 package from a raw firmware binary."""

from __future__ import annotations

import argparse
import pathlib
import struct
import time
import zlib

MAGIC = 0x57464D50  # Little-endian bytes: PMFW
FORMAT_VERSION = 1
HEADER_SIZE = 136

PROTOCOL_NONE = 0
PROTOCOL_SWD = 1

ID_NONE = 0
ID_DPIDR = 1
ID_DBGMCU_IDCODE = 2
ID_CUSTOM = 0xFF

FLAG_VERIFY = 1 << 0
FLAG_MASS_ERASE = 1 << 1
FLAG_RAW_BINARY = 1 << 2

# Header layout, little-endian; must stay byte-for-byte in sync with
# Drivers/target/package/target_package_format.h.
HEADER_FORMAT = "<IHHIIIIIHHBBHIIIIIHHHHHI32s24s10s"
HEADER_CRC_OFFSET = 12


def fixed_string(value: str, length: int, field: str) -> bytes:
    encoded = value.encode("utf-8")
    if not encoded or len(encoded) >= length:
        raise ValueError(f"{field} must encode to 1..{length - 1} UTF-8 bytes")
    return encoded + bytes(length - len(encoded))


def build_header(args: argparse.Namespace, image: bytes) -> bytes:
    package_size = HEADER_SIZE + len(image)
    flags = FLAG_RAW_BINARY
    if args.verify:
        flags |= FLAG_VERIFY
    if args.mass_erase:
        flags |= FLAG_MASS_ERASE

    values = (
        MAGIC,
        FORMAT_VERSION,
        HEADER_SIZE,
        package_size,
        0,  # header_crc32: zero while calculating header CRC
        zlib.crc32(image) & 0xFFFFFFFF,
        HEADER_SIZE,  # image_offset
        len(image),
        args.vendor_id,
        args.family_id,
        args.target_id_kind,
        PROTOCOL_SWD,
        args.algorithm_id,
        args.target_id_value,
        args.target_id_mask,
        args.flash_start,
        args.flash_size,
        args.erase_size,
        args.program_unit,
        flags,
        args.version_major,
        args.version_minor,
        args.version_patch,
        args.build_timestamp,
        fixed_string(args.firmware_name, 32, "firmware name"),
        fixed_string(args.target_name, 24, "target name"),
        bytes(10),
    )

    header = bytearray(struct.pack(HEADER_FORMAT, *values))
    if len(header) != HEADER_SIZE:
        raise RuntimeError(f"Internal header size mismatch: {len(header)}")

    header_crc = zlib.crc32(header) & 0xFFFFFFFF
    struct.pack_into("<I", header, HEADER_CRC_OFFSET, header_crc)
    return bytes(header)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Build a self-contained ProgMate .pmfw firmware package."
    )
    parser.add_argument("input_bin", type=pathlib.Path)
    parser.add_argument("output_pmfw", type=pathlib.Path)
    parser.add_argument("--firmware-name", required=True)
    parser.add_argument("--target-name", required=True)
    parser.add_argument("--vendor-id", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--family-id", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--target-id-kind", type=lambda x: int(x, 0),
                        choices=(ID_NONE, ID_DPIDR, ID_DBGMCU_IDCODE, ID_CUSTOM),
                        default=ID_NONE)
    parser.add_argument("--target-id-value", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--target-id-mask", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--algorithm-id", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--flash-start", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--flash-size", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--erase-size", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--program-unit", type=int, default=0)
    parser.add_argument("--version-major", type=int, default=1)
    parser.add_argument("--version-minor", type=int, default=0)
    parser.add_argument("--version-patch", type=int, default=0)
    parser.add_argument("--build-timestamp", type=int, default=int(time.time()))
    parser.add_argument("--no-verify", dest="verify", action="store_false")
    parser.add_argument("--mass-erase", action="store_true")
    parser.set_defaults(verify=True)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    image = args.input_bin.read_bytes()
    if not image:
        raise SystemExit("Error: input firmware image is empty")
    if len(image) > args.flash_size:
        raise SystemExit("Error: firmware image exceeds target Flash size")

    for field in ("vendor_id", "family_id", "algorithm_id", "flash_start",
                  "flash_size", "erase_size", "program_unit",
                  "version_major", "version_minor", "version_patch"):
        value = getattr(args, field)
        if value < 0:
            raise SystemExit(f"Error: {field} cannot be negative")

    header = build_header(args, image)
    args.output_pmfw.parent.mkdir(parents=True, exist_ok=True)
    args.output_pmfw.write_bytes(header + image)

    print(f"Package : {args.output_pmfw}")
    print(f"Size    : {HEADER_SIZE + len(image)} bytes")
    print(f"Image   : {len(image)} bytes")
    print(f"CRC32   : 0x{zlib.crc32(image) & 0xFFFFFFFF:08X}")
    print(f"Header  : {HEADER_SIZE} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
