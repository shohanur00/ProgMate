#ifndef TARGET_PACKAGE_FORMAT_H
#define TARGET_PACKAGE_FORMAT_H

/**
 * @file target_package_format.h
 * @brief On-flash ProgMate firmware package format (PMFW).
 *
 * Binary layout:
 *   [Target_PackageHeader_t][raw firmware image]
 *
 * All multi-byte fields are little-endian. The header is fixed at 178 bytes.
 * image_offset is an absolute offset from the beginning of the package.
 *
 * CRC rules:
 *   - header_crc32: CRC-32/IEEE over the complete header with header_crc32 = 0.
 *   - image_crc32:  CRC-32/IEEE over exactly image_size bytes at image_offset.
 *
 * This is a storage format only. It does not make the current Program Engine
 * capable of using every field; target-specific execution is handled separately.
 */

#include <stdint.h>

#define TARGET_PACKAGE_MAGIC             (0x57464D50UL) /* "PMFW" on little-endian */
#define TARGET_PACKAGE_FORMAT_VERSION    (2U)
#define TARGET_PACKAGE_HEADER_SIZE       (178U)
#define TARGET_PACKAGE_NAME_LENGTH       (32U)
#define TARGET_PACKAGE_TARGET_NAME_LENGTH (24U)

/* Package protocol identifiers. */
#define TARGET_PACKAGE_PROTOCOL_NONE     (0U)
#define TARGET_PACKAGE_PROTOCOL_SWD      (1U)

/* Target identification source. */
#define TARGET_PACKAGE_ID_NONE            (0U)
#define TARGET_PACKAGE_ID_DPIDR           (1U)
#define TARGET_PACKAGE_ID_DBGMCU_IDCODE   (2U)
#define TARGET_PACKAGE_ID_CUSTOM          (0xFFU)

/* Package flags. */
#define TARGET_PACKAGE_FLAG_VERIFY        (1U << 0)
#define TARGET_PACKAGE_FLAG_MASS_ERASE     (1U << 1)
#define TARGET_PACKAGE_FLAG_RAW_BINARY     (1U << 2)
#define TARGET_PACKAGE_FLAG_PAGE_ERASE     (1U << 3)

/* ProgMate-internal vendor/family registry identifiers. */
#define TARGET_PACKAGE_VENDOR_STMICROELECTRONICS (0x0001U)
#define TARGET_PACKAGE_FAMILY_STM32G0             (0x0001U)
#define TARGET_PACKAGE_FAMILY_STM32F4             (0x0002U)

/* ProgMate-internal algorithm identifiers. */
#define TARGET_PACKAGE_ALGORITHM_NONE      (0U)
#define TARGET_PACKAGE_ALGORITHM_STM32G0   (1U)
#define TARGET_PACKAGE_ALGORITHM_STM32F4   (2U)

/* Required target capabilities (package requirements, not runtime results). */
#define TARGET_CAP_SWD             (1UL << 0)
#define TARGET_CAP_JTAG            (1UL << 1)
#define TARGET_CAP_MASS_ERASE      (1UL << 2)
#define TARGET_CAP_PAGE_ERASE      (1UL << 3)
#define TARGET_CAP_READ_MEMORY     (1UL << 4)
#define TARGET_CAP_WRITE_MEMORY    (1UL << 5)
#define TARGET_CAP_VERIFY          (1UL << 6)
#define TARGET_CAP_UID             (1UL << 7)

#if defined(__GNUC__)
#define TARGET_PACKAGE_PACKED __attribute__((packed))
#else
#define TARGET_PACKAGE_PACKED
#pragma pack(push, 1)
#endif

typedef struct TARGET_PACKAGE_PACKED
{
    uint32_t magic;
    uint16_t format_version;
    uint16_t header_size;

    uint32_t package_size;
    uint32_t header_crc32;
    uint32_t image_crc32;
    uint32_t image_offset;
    uint32_t image_size;

    uint16_t target_vendor_id;
    uint16_t target_family_id;

    uint8_t  target_id_kind;
    uint8_t  protocol_id;
    uint16_t algorithm_id;

    /* Optional generic target ID, plus expected debug/core identifiers. */
    uint32_t target_id_value;
    uint32_t target_id_mask;
    uint32_t dp_idcode;
    uint32_t dp_idcode_mask;
    uint32_t cpuid;
    uint32_t cpuid_mask;

    /* DBGMCU_IDCODE components; zero masks disable their comparisons. */
    uint16_t device_id;
    uint16_t device_id_mask;
    uint16_t revision_id;
    uint16_t revision_id_mask;

    /* Expected memory map and capacity. */
    uint32_t flash_start_address;
    uint32_t flash_size_bytes;
    uint32_t sram_start_address;
    uint32_t sram_size_bytes;

    /* Flash geometry and required target capabilities. */
    uint32_t erase_unit_bytes;
    uint32_t required_capabilities;
    uint16_t program_unit_bytes;
    uint16_t package_flags;

    uint16_t firmware_version_major;
    uint16_t firmware_version_minor;
    uint16_t firmware_version_patch;

    uint32_t build_timestamp;

    char firmware_name[TARGET_PACKAGE_NAME_LENGTH];
    char target_name[TARGET_PACKAGE_TARGET_NAME_LENGTH];

    uint8_t reserved[16];
} Target_PackageHeader_t;

#if !defined(__GNUC__)
#pragma pack(pop)
#endif

#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
_Static_assert(sizeof(Target_PackageHeader_t) == TARGET_PACKAGE_HEADER_SIZE,
               "Target package header must be exactly 178 bytes");
#endif

#endif /* TARGET_PACKAGE_FORMAT_H */
