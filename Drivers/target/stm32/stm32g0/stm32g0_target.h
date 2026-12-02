#ifndef STM32G0_TARGET_H
#define STM32G0_TARGET_H

/**
 * @file    stm32g0_target.h
 * @brief   STM32G0 target descriptor used by the generic SWD Program Engine.
 */

#include "../../target_flash.h"

/* STM32G030F6: 32 KB user Flash. Keep geometry defined in one place. */
#define STM32G0_FLASH_START       0x08000000UL
#define STM32G0_FLASH_SIZE_BYTES  (32UL * 1024UL)

extern const Target_Flash_t STM32G0_FlashTarget;

#endif /* STM32G0_TARGET_H */
