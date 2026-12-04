#ifndef STM32G0_TARGET_H
#define STM32G0_TARGET_H
#include "../../target_flash.h"
#include "../../package/target_package_format.h"

#define STM32G0_FLASH_START        0x08000000UL

/*
 * Descriptor limits are the maximum geometry across the currently supported
 * device-table entries. At present that table contains only STM32G030F6:
 * 32-Kbyte Flash, 8-Kbyte SRAM, single bank, 2-Kbyte pages.
 *
 * Keep the legacy SIZE/MAX_SIZE names as aliases so existing package tooling
 * and source references remain compatible.
 */
#define STM32G0_FLASH_SIZE_BYTES      (32UL * 1024UL)
#define STM32G0_FLASH_MAX_SIZE_BYTES  STM32G0_FLASH_SIZE_BYTES
#define STM32G0_SRAM_START            0x20000000UL
#define STM32G0_SRAM_SIZE_BYTES       (8UL * 1024UL)
#define STM32G0_FLASH_ERASE_UNIT      2048UL
#define STM32G0_FLASH_PROGRAM_UNIT    8U

extern const Target_Flash_t STM32G0_FlashTarget;
#endif /* STM32G0_TARGET_H */
