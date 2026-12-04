#include "target_image.h"
#include "../../target/stm32/stm32f4/stm32f4_target.h"

/*
 * STM32F401RCT6 standalone PC13 blink firmware.
 * HSI = 16 MHz; SysTick provides a 1 ms timebase.
 * PC13 toggles every 200 ms (200 ms ON, 200 ms OFF).
 * Image length is deliberately 203 bytes to exercise final-word padding.
 * The three bytes after the original 200-byte image are 0xFF; the Program
 * Engine must synthesize one additional 0xFF byte for the 204-byte write.
 * Cortex-M4 Thumb image linked at 0x08000000.
 * Binary excludes RAM .bss; g_ms_ticks is explicitly initialized at startup.
 */
#define F4_PC13_IMAGE_BYTES 203UL
#define F4_PC13_IMAGE_WORDS ((F4_PC13_IMAGE_BYTES + 3UL) / sizeof(uint32_t))

static const uint32_t g_target_image_f4[F4_PC13_IMAGE_WORDS] =
{
    0x20010000UL, 0x08000041UL, 0x080000B5UL, 0x080000B5UL, 0x080000B5UL, 0x080000B5UL, 0x080000B5UL, 0x00000000UL, 0x00000000UL, 0x00000000UL, 0x00000000UL, 0x080000B5UL, 0x080000B5UL, 0x00000000UL, 0x080000B5UL, 0x080000B9UL, 0x22014818UL, 0xF6434B1AUL, 0x6801647FUL, 0x0104F041UL, 0x68006001UL, 0x68014814UL, 0x619BF362UL, 0x60012200UL, 0xF4216841UL, 0x60415100UL, 0xF0216881UL, 0x60816140UL, 0xF02168C1UL, 0x60C16140UL, 0xF4216941UL, 0x61415100UL, 0x600A490AUL, 0x609A605CUL, 0x601A2207UL, 0x680B680AUL, 0x2BC81A9BUL, 0x6943D3FBUL, 0xF48332C8UL, 0x61435300UL, 0xBF00E7F5UL, 0x40023830UL, 0x40020800UL, 0x20000000UL, 0xE000E010UL, 0xD4D4E7FEUL, 0x68014802UL, 0x60013101UL, 0xBF004770UL, 0x20000000UL, 0xFFFFFFFFUL
};

const Target_ImagePackage_t g_target_package_f4 =
{
    .metadata =
    {
        .magic = TARGET_PACKAGE_MAGIC,
        .format_version = TARGET_PACKAGE_FORMAT_VERSION,
        .header_size = TARGET_PACKAGE_HEADER_SIZE,
        .package_size = TARGET_PACKAGE_HEADER_SIZE + F4_PC13_IMAGE_BYTES,
        .header_crc32 = 0x3FC2F3DEUL,
        .image_crc32 = 0xA3CC3E1FUL,
        .image_offset = TARGET_PACKAGE_HEADER_SIZE,
        .image_size = F4_PC13_IMAGE_BYTES,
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
        .required_capabilities = TARGET_CAP_SWD | TARGET_CAP_PAGE_ERASE |
                                 TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                                 TARGET_CAP_VERIFY,
        .program_unit_bytes = STM32F4_FLASH_PROGRAM_UNIT,
        .package_flags = TARGET_PACKAGE_FLAG_VERIFY | TARGET_PACKAGE_FLAG_PAGE_ERASE |
                         TARGET_PACKAGE_FLAG_RAW_BINARY,
        .firmware_version_major = 1U,
        .firmware_version_minor = 0U,
        .firmware_version_patch = 0U,
        .build_timestamp = 0UL,
        .firmware_name = "STM32F401 PC13 Blink",
        .target_name = "STM32F401RCT6",
        .reserved = {0U}
    },
    .image = g_target_image_f4
};
