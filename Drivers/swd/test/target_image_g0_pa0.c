#include "target_image.h"
#include "../../target/stm32/stm32g0/stm32g0_target.h"

/*
 * STM32G030F6P6 PA0 LED blink image for the generic Flash padding test.
 *
 * Image size is intentionally 203 bytes. STM32G0 uses an 8-byte
 * Double-Word programming unit, so the Program Engine must program and
 * verify 208 bytes, appending five 0xFF bytes without changing image_size
 * or image_crc32.
 *
 * The target image is a Cortex-M0+ Thumb binary linked at 0x08000000.
 * It enables GPIOA, configures PA0 as output, and toggles PA0 continuously.
 * HSI/default clock is sufficient; the delay is a simple software loop.
 */
#define G0_PA0_IMAGE_BYTES 203UL
#define G0_PA0_IMAGE_WORDS ((G0_PA0_IMAGE_BYTES + 3UL) / sizeof(uint32_t))

const uint32_t g_target_image[G_TARGET_IMAGE_WORDS] =
{
    0x20002000UL, 0x08000041UL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL,
    0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL, 0x0800006BUL,
    0x6801480AUL, 0x43112201UL, 0x48096001UL, 0x22036801UL, 0x22014391UL, 0x60014311UL, 0x68204C06UL, 0x40482101UL,
    0x4A056020UL, 0xD1FD3A01UL, 0xE7FEE7F7UL, 0x40021034UL, 0x50000000UL, 0x50000014UL, 0x00100000UL, 0xFFFFFFFFUL,
    0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL,
    0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL,
    0xFFFFFFFFUL, 0xFFFFFFFFUL, 0xFFFFFFFFUL
};

const Target_ImagePackage_t g_target_package =
{
    .metadata =
    {
        .magic = TARGET_PACKAGE_MAGIC,
        .format_version = TARGET_PACKAGE_FORMAT_VERSION,
        .header_size = TARGET_PACKAGE_HEADER_SIZE,
        .package_size = TARGET_PACKAGE_HEADER_SIZE + G0_PA0_IMAGE_BYTES,
        .header_crc32 = 0x5A7FD3E4UL,
        .image_crc32 = 0xBF7F4CA6UL,
        .image_offset = TARGET_PACKAGE_HEADER_SIZE,
        .image_size = G0_PA0_IMAGE_BYTES,
        .target_vendor_id = TARGET_PACKAGE_VENDOR_STMICROELECTRONICS,
        .target_family_id = TARGET_PACKAGE_FAMILY_STM32G0,
        .target_id_kind = TARGET_PACKAGE_ID_NONE,
        .protocol_id = TARGET_PACKAGE_PROTOCOL_SWD,
        .algorithm_id = TARGET_PACKAGE_ALGORITHM_STM32G0,
        .target_id_value = 0UL,
        .target_id_mask = 0UL,
        .dp_idcode = 0x0BC11477UL,
        .dp_idcode_mask = 0xFFFFFFFFUL,
        .cpuid = 0UL,
        .cpuid_mask = 0UL,
        .device_id = 0x0466U,
        .device_id_mask = 0x0FFFU,
        .revision_id = 0U,
        .revision_id_mask = 0U,
        .flash_start_address = STM32G0_FLASH_START,
        .flash_size_bytes = STM32G0_FLASH_SIZE_BYTES,
        .sram_start_address = STM32G0_SRAM_START,
        .sram_size_bytes = STM32G0_SRAM_SIZE_BYTES,
        .erase_unit_bytes = STM32G0_FLASH_ERASE_UNIT,
        .required_capabilities = TARGET_CAP_SWD | TARGET_CAP_PAGE_ERASE |
                                 TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                                 TARGET_CAP_VERIFY,
        .program_unit_bytes = STM32G0_FLASH_PROGRAM_UNIT,
        .package_flags = TARGET_PACKAGE_FLAG_VERIFY | TARGET_PACKAGE_FLAG_PAGE_ERASE |
                         TARGET_PACKAGE_FLAG_RAW_BINARY,
        .firmware_version_major = 1U,
        .firmware_version_minor = 0U,
        .firmware_version_patch = 0U,
        .build_timestamp = 0UL,
        .firmware_name = "STM32G030 PA0 Padding Test",
        .target_name = "STM32G030F6P6",
        .reserved = {0U}
    },
    .image = g_target_image
};
