#ifndef STM32F4_TARGET_H
#define STM32F4_TARGET_H

#include "../../target_flash.h"
#include "../../package/target_package_format.h"

/*
 * STM32F4 Group A/B common Flash map.
 * STM32F4_FLASH_SIZE_BYTES remains the 256 KB reference package capacity
 * used by the existing STM32F401RCT6 test image.
 */
#define STM32F4_FLASH_START             0x08000000UL
#define STM32F4_FLASH_SIZE_BYTES        (256UL * 1024UL)
#define STM32F4_FLASH_MAX_SIZE_BYTES    (1024UL * 1024UL)

/* Existing reference package memory map (STM32F401 test target). */
#define STM32F4_SRAM_START              0x20000000UL
#define STM32F4_SRAM_SIZE_BYTES         (64UL * 1024UL) /* F401xB/C reference */
#define STM32F4_SRAM_MAX_SIZE_BYTES     (256UL * 1024UL) /* largest supported contiguous SRAM */

#define STM32F4_FLASH_MIN_SECTOR_BYTES  (16UL * 1024UL)
#define STM32F4_FLASH_PROGRAM_UNIT      4U

extern const Target_Flash_t STM32F4_FlashTarget;

#endif /* STM32F4_TARGET_H */
