/**
 * @file    stm32g0_target.c
 * @brief   Bind the STM32G0 Flash driver to the generic target interface.
 */

#include "stm32g0_target.h"
#include "stm32g0_flash.h"

static SWD_Status_t Target_Unlock(void *context)
{
    (void)context;
    return STM32G0_Flash_Unlock();
}

static SWD_Status_t Target_Lock(void *context)
{
    (void)context;
    return STM32G0_Flash_Lock();
}

static SWD_Status_t Target_EraseAll(void *context)
{
    (void)context;
    return STM32G0_Flash_MassErase();
}

static SWD_Status_t Target_Program(void *context, uint32_t address,
                                   const uint32_t *data, uint32_t words)
{
    (void)context;
    return STM32G0_Flash_Program(address, data, words);
}

static SWD_Status_t Target_Verify(void *context, uint32_t address,
                                  const uint32_t *data, uint32_t words,
                                  uint32_t *mismatches)
{
    (void)context;
    return STM32G0_Flash_Verify(address, data, words, mismatches);
}

static const Target_FlashOps_t s_stm32g0_flash_ops =
{
    .unlock    = Target_Unlock,
    .lock      = Target_Lock,
    .erase_all = Target_EraseAll,
    .program   = Target_Program,
    .verify    = Target_Verify
};

const Target_Flash_t STM32G0_FlashTarget =
{
    .flash_start = STM32G0_FLASH_START,
    .flash_size  = STM32G0_FLASH_SIZE_BYTES,
    .ops         = &s_stm32g0_flash_ops,
    .context     = 0
};
