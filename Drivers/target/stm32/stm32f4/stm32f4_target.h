#ifndef STM32F4_TARGET_H
#define STM32F4_TARGET_H

#include "../../target_flash.h"
#include "../../package/target_package_format.h"

/* First supported F4 device: STM32F401RCT6 (256 KB Flash, 64 KB SRAM). */
#define STM32F4_FLASH_START             0x08000000UL
#define STM32F4_FLASH_SIZE_BYTES        (256UL * 1024UL)
#define STM32F4_FLASH_MAX_SIZE_BYTES    (256UL * 1024UL)
#define STM32F4_SRAM_START              0x20000000UL
#define STM32F4_SRAM_SIZE_BYTES         (64UL * 1024UL)

/* F401 main Flash uses non-uniform sectors; 16 KB is the smallest sector. */
#define STM32F4_FLASH_MIN_SECTOR_BYTES  (16UL * 1024UL)
#define STM32F4_FLASH_PROGRAM_UNIT      4U

extern const Target_Flash_t STM32F4_FlashTarget;

#endif /* STM32F4_TARGET_H */
