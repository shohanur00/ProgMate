#ifndef STM32G0_TARGET_H
#define STM32G0_TARGET_H
#include "../../target_flash.h"
#include "../../package/target_package_format.h"

#define STM32G0_FLASH_START        0x08000000UL
#define STM32G0_FLASH_SIZE_BYTES      (32UL * 1024UL)
/* TODO: maintainer to confirm against the reference manual; driver supports single-bank parts only, EraseRange keeps BKER = 0. */
#define STM32G0_FLASH_MAX_SIZE_BYTES (64UL * 1024UL)
#define STM32G0_SRAM_START         0x20000000UL
#define STM32G0_SRAM_SIZE_BYTES    (8UL * 1024UL) /* STM32G030x6/x8 */
#define STM32G0_FLASH_ERASE_UNIT   2048UL
#define STM32G0_FLASH_PROGRAM_UNIT 8U

extern const Target_Flash_t STM32G0_FlashTarget;
#endif /* STM32G0_TARGET_H */
