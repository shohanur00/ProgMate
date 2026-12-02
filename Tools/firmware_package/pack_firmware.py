#!/usr/bin/env python3
"""Create a ProgMate PMFW v2 package from a raw firmware binary."""

from __future__ import annotations

import argparse
import pathlib
import struct
import time
import zlib

MAGIC = 0x57464D50  # Little-endian bytes: PMFW
FORMAT_VERSION = 2
HEADER_SIZE = 178

PROTOCOL_SWD = 1

ID_NONE = 0
ID_DPIDR = 1
ID_DBGMCU_IDCODE = 2
ID_CUSTOM = 0xFF

FLAG_VERIFY = 1 << 0
FLAG_MASS_ERASE = 1 << 1
FLAG_RAW_BINARY = 1 << 2
FLAG_PAGE_ERASE = 1 << 3

# Header layout, little-endian; must stay byte-for-byte in sync with
# Drivers/target/package/target_package_format.h.
HEADER_FORMAT = "<IHHIIIIIHHBBHIIIIIIHHHHIIIIIIHHHHHI32s24s16s"
HEADER_CRC_OFFSET = 12
UINT16_MAX = 0xFFFF
UINT32_MAX = 0xFFFFFFFF


def fixed_string(value: str, length: int, field: str) -> bytes:
    encoded = value.encode("utf-8")
    if not encoded or len(encoded) >= length:
        raise ValueError(f"{field} must encode to 1..{length - 1} UTF-8 bytes")
    return encoded + bytes(length - len(encoded))


def require_range(name: str, value: int, maximum: int) -> None:
    if not 0 <= value <= maximum:
        raise ValueError(f"{name} must be in range 0..0x{maximum:X}")


def build_header(args: argparse.Namespace, image: bytes) -> bytes:
    package_size = HEADER_SIZE + len(image)
    if package_size > UINT32_MAX:
        raise ValueError("package is too large for the v2 format")

    flags = FLAG_RAW_BINARY
    if args.verify:
        flags |= FLAG_VERIFY
    if args.mass_erase:
        flags |= FLAG_MASS_ERASE
    if args.page_erase:
        flags |= FLAG_PAGE_ERASE

    values = (
        MAGIC,
        FORMAT_VERSION,
        HEADER_SIZE,
        package_size,
        0,  # header_crc32: zero while calculating header CRC
        zlib.crc32(image) & UINT32_MAX,
        HEADER_SIZE,  # image_offset
        len(image),
        args.vendor_id,
        args.family_id,
        args.target_id_kind,
        PROTOCOL_SWD,
        args.algorithm_id,
        args.target_id_value,
        args.target_id_mask,
        args.dpidr,
        args.dpidr_mask,
        args.cpuid,
        args.cpuid_mask,
        args.device_id,
        args.device_id_mask,
        args.revision_id,
        args.revision_id_mask,
        args.flash_start,
        args.flash_size,
        args.sram_start,
        args.sram_size,
        args.erase_size,
        args.required_capabilities,
        args.program_unit,
        flags,
        args.version_major,
        args.version_minor,
        args.version_patch,
        args.build_timestamp,
        fixed_string(args.firmware_name, 32, "firmware name"),
        fixed_string(args.target_name, 24, "target name"),
        bytes(16),
    )

    header = bytearray(struct.pack(HEADER_FORMAT, *values))
    if len(header) != HEADER_SIZE:
        raise RuntimeError(f"Internal header size mismatch: {len(header)}")

    header_crc = zlib.crc32(header) & UINT32_MAX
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
    parser.add_argument("--dpidr", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--dpidr-mask", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--device-id", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--device-id-mask", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--revision-id", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--revision-id-mask", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--cpuid", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--cpuid-mask", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--algorithm-id", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--flash-start", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--flash-size", type=lambda x: int(x, 0), required=True)
    parser.add_argument("--sram-start", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--sram-size", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--erase-size", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--required-capabilities", type=lambda x: int(x, 0), default=0)
    parser.add_argument("--program-unit", type=int, default=0)
    parser.add_argument("--version-major", type=int, default=1)
    parser.add_argument("--version-minor", type=int, default=0)
    parser.add_argument("--version-patch", type=int, default=0)
    parser.add_argument("--build-timestamp", type=int, default=int(time.time()))
    parser.add_argument("--no-verify", dest="verify", action="store_false")
    parser.add_argument("--mass-erase", action="store_true")
    parser.add_argument("--page-erase", action="store_true")
    parser.set_defaults(verify=True)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    image = args.input_bin.read_bytes()
    if not image:
        raise SystemExit("Error: input firmware image is empty")

    try:
        require_range("vendor-id", args.vendor_id, UINT16_MAX)
        require_range("family-id", args.family_id, UINT16_MAX)
        require_range("algorithm-id", args.algorithm_id, UINT16_MAX)
        require_range("target-id-value", args.target_id_value, UINT32_MAX)
        require_range("target-id-mask", args.target_id_mask, UINT32_MAX)
        require_range("dpidr", args.dpidr, UINT32_MAX)
        require_range("dpidr-mask", args.dpidr_mask, UINT32_MAX)
        require_range("cpuid", args.cpuid, UINT32_MAX)
        require_range("cpuid-mask", args.cpuid_mask, UINT32_MAX)
        require_range("device-id", args.device_id, UINT16_MAX)
        require_range("device-id-mask", args.device_id_mask, UINT16_MAX)
        require_range("revision-id", args.revision_id, UINT16_MAX)
        require_range("revision-id-mask", args.revision_id_mask, UINT16_MAX)
        require_range("flash-start", args.flash_start, UINT32_MAX)
        require_range("flash-size", args.flash_size, UINT32_MAX)
        require_range("sram-start", args.sram_start, UINT32_MAX)
        require_range("sram-size", args.sram_size, UINT32_MAX)
        require_range("erase-size", args.erase_size, UINT32_MAX)
        require_range("required-capabilities", args.required_capabilities, UINT32_MAX)
        require_range("program-unit", args.program_unit, UINT16_MAX)
        require_range("version-major", args.version_major, UINT16_MAX)
        require_range("version-minor", args.version_minor, UINT16_MAX)
        require_range("version-patch", args.version_patch, UINT16_MAX)
        require_range("build-timestamp", args.build_timestamp, UINT32_MAX)
        fixed_string(args.firmware_name, 32, "firmware name")
        fixed_string(args.target_name, 24, "target name")
    except (ValueError, UnicodeError) as error:
        raise SystemExit(f"Error: {error}") from error

    if args.mass_erase and args.page_erase:
        raise SystemExit("Error: choose either --mass-erase or --page-erase")
    if args.page_erase:
        if args.erase_size == 0 or args.flash_start % args.erase_size != 0:
            raise SystemExit("Error: page erase requires a non-zero erase-size and aligned flash-start")
        erase_span = ((len(image) + args.erase_size - 1) // args.erase_size) * args.erase_size
        if erase_span > args.flash_size:
            raise SystemExit("Error: page erase span exceeds target Flash capacity")

    if args.flash_size == 0 or len(image) > args.flash_size:
        raise SystemExit("Error: firmware image exceeds or has no target Flash capacity")
    if args.flash_start + args.flash_size > UINT32_MAX + 1:
        raise SystemExit("Error: target Flash address range overflows 32-bit address space")
    if len(image) > UINT32_MAX - HEADER_SIZE:
        raise SystemExit("Error: firmware image is too large for the v2 package format")
    if args.target_id_kind != ID_NONE and args.target_id_mask == 0:
        raise SystemExit("Error: target ID mask must be non-zero when ID checking is enabled")

    header = build_header(args, image)
    args.output_pmfw.parent.mkdir(parents=True, exist_ok=True)
    args.output_pmfw.write_bytes(header + image)

    print(f"Package : {args.output_pmfw}")
    print(f"Size    : {HEADER_SIZE + len(image)} bytes")
    print(f"Image   : {len(image)} bytes")
    print(f"CRC32   : 0x{zlib.crc32(image) & UINT32_MAX:08X}")
    print(f"Header  : {HEADER_SIZE} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
