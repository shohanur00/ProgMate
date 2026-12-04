# ProgMate Firmware Package (PMFW) — Format v2

A PMFW file is the exact byte sequence intended to be stored in the external SPI
Flash. Each package is self-contained:

```text
Offset 0
+--------------------------------------+
| Target_PackageHeader_t (178 bytes)   |
+--------------------------------------+
| Raw firmware image                   |
| image_offset .. image_offset+size    |
+--------------------------------------+
| End of package (no trailing bytes)   |
+--------------------------------------+
```

Version 2 currently requires `image_offset == header_size == 178` and
`package_size == image_offset + image_size`. Version 2 adds expected DP/core
IDs, device/revision IDs, SRAM geometry, and required target capabilities. The image is a raw binary, not an ELF or Intel HEX file. Its first byte is programmed at
`flash_start_address`.

## Header fields

All multi-byte integers are little-endian. The C definition is
`Drivers/target/package/target_package_format.h`.

| Field | Type | Meaning |
|---|---:|---|
| magic | u32 | `0x57464D50`, bytes `PMFW` |
| format_version | u16 | Package format version; currently 2 |
| header_size | u16 | Header length; exactly 178 bytes |
| package_size | u32 | Complete package length in bytes |
| header_crc32 | u32 | CRC-32/IEEE of the header with this field set to zero |
| image_crc32 | u32 | CRC-32/IEEE of the raw firmware image |
| image_offset | u32 | Image offset from package start; 178 in v2 |
| image_size | u32 | Firmware image length in bytes |
| target_vendor_id | u16 | ProgMate-defined vendor identifier |
| target_family_id | u16 | ProgMate-defined MCU family identifier |
| target_id_kind | u8 | 0 none, 1 DPIDR, 2 DBGMCU_IDCODE, 255 custom |
| protocol_id | u8 | 0 none, 1 SWD |
| algorithm_id | u16 | Target Flash algorithm selector |
| target_id_value | u32 | Expected target identification value |
| target_id_mask | u32 | Mask applied when comparing the optional generic target ID |
| dp_idcode / dp_idcode_mask | u32 x2 | Expected SW-DP IDCODE and comparison mask |
| cpuid / cpuid_mask | u32 x2 | Expected ARM CPUID and comparison mask |
| device_id / device_id_mask | u16 x2 | Expected DBGMCU device ID and comparison mask |
| revision_id / revision_id_mask | u16 x2 | Expected DBGMCU revision ID and comparison mask |
| flash_start_address | u32 | Target Flash address where image byte 0 is written |
| flash_size_bytes | u32 | Exact Flash size expected from the connected chip; must not exceed the selected driver maximum |
| sram_start_address | u32 | Expected SRAM base address |
| sram_size_bytes | u32 | Expected SRAM capacity |
| erase_unit_bytes | u32 | Target erase unit; 0 if not specified |
| required_capabilities | u32 | Required SWD/erase/read/write/verify/UID capabilities |
| program_unit_bytes | u16 | Minimum programming unit; 0 if not specified |
| package_flags | u16 | Bit 0 verify, bit 1 mass erase, bit 2 raw binary, bit 3 page/range erase |
| firmware_version_* | u16 x3 | Firmware semantic version |
| build_timestamp | u32 | Unix timestamp; 0 if unavailable |
| firmware_name | char[32] | NUL-terminated display name |
| target_name | char[24] | NUL-terminated MCU/target name |
| reserved | u8[16] | Must be zero in v2 |

## CRC definition

Both CRC fields use CRC-32/IEEE (reflected polynomial 0xEDB88320,
initial value 0xFFFFFFFF, final XOR 0xFFFFFFFF), matching
`Libraries/crc/CRC32_IEEE()`.

The header CRC is calculated over all 178 header bytes after setting
`header_crc32` to zero. The image CRC is calculated over exactly
`image_size` bytes; padding is not included.

## Safety validation before programming

The package reader must reject a package unless all of these checks pass:

1. Magic, format version and header size are supported.
2. Header CRC is valid.
3. `package_size`, `image_offset` and `image_size` are internally consistent
   and fit inside the stored package.
4. Image CRC is valid.
5. Firmware and target names are NUL-terminated.
6. Image size is non-zero and does not exceed `flash_size_bytes`.
7. `flash_start_address + image_size` does not overflow the 32-bit address space.
8. The selected target driver supports the package's protocol and algorithm.
9. Every enabled DP IDCODE, device ID, revision ID, CPUID, or optional custom
   target-ID comparison matches its corresponding masked expected value.
10. Detected Flash/SRAM geometry is compatible with the package requirements.
11. The selected target driver provides every bit set in required_capabilities.

Capability bits are defined by TARGET_CAP_* in the C header: SWD, JTAG,
mass erase, page erase, memory read/write, verify, and UID access. A package
sets only the capabilities its selected target algorithm actually requires.

A CRC detects accidental corruption; it is not a cryptographic signature and
does not authenticate the package.

## Identifiers

Vendor IDs, family IDs and algorithm IDs are ProgMate's own registry values,
not assumed to be JEDEC or ARM-assigned IDs. Keep assignments stable and
document new values before adding target support.

For the first STM32G0 package, use vendor ID 0x0001, family ID 0x0001 and
algorithm ID 1. These are ProgMate-internal registry values. The known SW-DP
IDCODE may be populated independently. Keep device_id/revision_id masks zero
until their exact STM32G030 values and comparison policy are confirmed; a zero
mask explicitly disables that optional comparison. Do not guess silicon IDs.

Example for the existing 32 KB STM32G030F6 raw image:

    python Tools/firmware_package/pack_firmware.py flash.bin STM32G030F6_Bootloader.pmfw \
      --firmware-name STM32G030F6_Bootloader \
      --target-name STM32G030F6 \
      --vendor-id 0x0001 --family-id 0x0001 \
      --target-id-kind 0 \
      --algorithm-id 1 \
      --flash-start 0x08000000 --flash-size 0x8000 \
      --erase-size 0x800 --program-unit 8 \
      --mass-erase

The input file must be the raw binary corresponding to the target image. Use
--mass-erase for a full-chip erase or --page-erase to erase only the pages
intersecting the firmware image. Page erase rounds the image span up to the
target erase-unit boundary. The two options are mutually exclusive. Omitting
both preserves the legacy mass-erase behavior.

For page erase, replace --mass-erase with:

      --page-erase

The example intentionally leaves automatic target-ID matching disabled until
the correct STM32G030 ID register and mask are confirmed.

## Building a package

The standard-library-only packer is `Tools/firmware_package/pack_firmware.py`.
It accepts a raw `.bin` and emits a `.pmfw` file containing the 178-byte
header followed immediately by the firmware image.

The package format is independent of the ProgMate main firmware version.
Adding another MCU normally requires a new target algorithm/descriptor, not a
new package format.
