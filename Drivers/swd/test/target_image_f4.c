#include "target_image.h"
#include "../../target/stm32/stm32f4/stm32f4_target.h"

/*
 * The payload is reused only as a programming/verify test image.
 * It was built for STM32G030 and MUST NOT be executed on STM32F401.
 * The F4 test deliberately leaves the target halted after verification.
 */
const Target_ImagePackage_t g_target_package_f4 =
{
    .metadata =
    {
        .magic = TARGET_PACKAGE_MAGIC,
        .format_version = TARGET_PACKAGE_FORMAT_VERSION,
        .header_size = TARGET_PACKAGE_HEADER_SIZE,
        .package_size = TARGET_PACKAGE_HEADER_SIZE + G_TARGET_IMAGE_BYTES,
        .header_crc32 = 0UL,
        .image_crc32 = 0x6409ED90UL,
        .image_offset = TARGET_PACKAGE_HEADER_SIZE,
        .image_size = G_TARGET_IMAGE_BYTES,
        .target_vendor_id = TARGET_PACKAGE_VENDOR_STMICROELECTRONICS,
        .target_family_id = TARGET_PACKAGE_FAMILY_STM32F4,
        .target_id_kind = TARGET_PACKAGE_ID_NONE,
        .protocol_id = TARGET_PACKAGE_PROTOCOL_SWD,
        .algorithm_id = TARGET_PACKAGE_ALGORITHM_STM32F4,
        .target_id_value = 0UL,
        .target_id_mask = 0UL,
        .dp_idcode = 0x2BA01477UL,
        .dp_idcode_mask = 0xFFFFFFFFUL,
        .cpuid = 0x410FC241UL,
        .cpuid_mask = 0xFFFFFFFFUL,
        .device_id = 0U,
        .device_id_mask = 0U,
        .revision_id = 0U,
        .revision_id_mask = 0U,
        .flash_start_address = STM32F4_FLASH_START,
        .flash_size_bytes = STM32F4_FLASH_SIZE_BYTES,
        .sram_start_address = STM32F4_SRAM_START,
        .sram_size_bytes = STM32F4_SRAM_SIZE_BYTES,
        .erase_unit_bytes = STM32F4_FLASH_MIN_SECTOR_BYTES,
        .required_capabilities = TARGET_CAP_SWD | TARGET_CAP_MASS_ERASE |
                                 TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                                 TARGET_CAP_VERIFY,
        .program_unit_bytes = STM32F4_FLASH_PROGRAM_UNIT,
        .package_flags = TARGET_PACKAGE_FLAG_VERIFY | TARGET_PACKAGE_FLAG_MASS_ERASE |
                         TARGET_PACKAGE_FLAG_RAW_BINARY,
        .firmware_version_major = 1U,
        .firmware_version_minor = 0U,
        .firmware_version_patch = 0U,
        .build_timestamp = 0UL,
        .firmware_name = "ProgMate F4 Flash Test",
        .target_name = "STM32F401RCT6",
        .reserved = {0U}
    },
    .image = g_target_image
};
