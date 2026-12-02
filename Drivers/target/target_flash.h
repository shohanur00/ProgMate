#ifndef TARGET_FLASH_H
#define TARGET_FLASH_H

/**
 * @file    target_flash.h
 * @brief   MCU-independent Flash operations required by the SWD Program Engine.
 */

#include <stdint.h>
#include "../../swd/swd_types.h"

typedef struct
{
    SWD_Status_t (*unlock)(void *context);
    SWD_Status_t (*lock)(void *context);
    SWD_Status_t (*erase_all)(void *context);
    SWD_Status_t (*program)(void *context, uint32_t address,
                            const uint32_t *data, uint32_t words);
    SWD_Status_t (*verify)(void *context, uint32_t address,
                           const uint32_t *data, uint32_t words,
                           uint32_t *mismatches);
} Target_FlashOps_t;

/**
 * @brief Description and operations for one selected target's Flash.
 *
 * flash_start and flash_size describe the writable image region. The context
 * pointer is passed unchanged to every operation and may be NULL.
 */
typedef struct
{
    uint32_t flash_start;
    uint32_t flash_size;
    const Target_FlashOps_t *ops;
    void *context;
} Target_Flash_t;

#endif /* TARGET_FLASH_H */
