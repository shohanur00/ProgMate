/**
 * STM32G0 identity reader and generic Flash-driver adapter.
 */
#include "stm32g0_target.h"
#include "stm32g0_flash.h"
#include "../../../swd/swd.h"
#include "../../../swd/mem/swd_mem.h"
#include <stddef.h>


#define STM32G0_DBGMCU_IDCODE_ADDRESS 0x40015800UL
#define STM32G0_FLASH_SIZE_ADDRESS    0x1FFF75E0UL
#define CORTEX_M_CPUID_ADDRESS        0xE000ED00UL
#define STM32G0_DEVICE_ID_G030        0x0466UL

static STM32G0_FlashContext_t s_stm32g0_flash_context =
{
    .flash_size_bytes = STM32G0_FLASH_SIZE_BYTES
};

static SWD_Status_t Target_ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    SWD_Status_t status;
    uint32_t flash_size_kb = 0U;
    STM32G0_FlashContext_t *flash_context = (STM32G0_FlashContext_t *)context;

    if ((info == 0) || (flash_context == 0)) { return SWD_STATUS_INVALID_PARAM; }

    /* Never retain a previous target's capacity after a failed re-probe. */
    flash_context->flash_size_bytes = 0U;

    info->dp_idcode = 0U;
    info->cpuid = 0U;
    info->dbg_idcode = 0U;
    info->device_id = 0U;
    info->revision_id = 0U;
    info->flash_size_bytes = 0U;
    info->sram_start_address = 0U;
    info->sram_size_bytes = 0U;

    status = SWD_ReadDPIDCODE(&info->dp_idcode);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Mem_Read32(CORTEX_M_CPUID_ADDRESS, &info->cpuid);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Mem_Read32(STM32G0_DBGMCU_IDCODE_ADDRESS, &info->dbg_idcode);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Mem_Read32(STM32G0_FLASH_SIZE_ADDRESS, &flash_size_kb);
    if (status != SWD_STATUS_OK) { return status; }

    info->flash_size_bytes = (flash_size_kb & 0xFFFFUL) * 1024UL;
    info->device_id = info->dbg_idcode & 0x0FFFUL;
    info->revision_id = (info->dbg_idcode >> 16U) & 0xFFFFUL;
    if (info->device_id != STM32G0_DEVICE_ID_G030)
    {
        info->flash_size_bytes = 0U;
        return SWD_STATUS_INVALID_PARAM;
    }
    info->sram_start_address = STM32G0_SRAM_START;
    info->sram_size_bytes = STM32G0_SRAM_SIZE_BYTES;
    status = STM32G0_Flash_SetSize(flash_context, info->flash_size_bytes);
    if (status != SWD_STATUS_OK)
    {
        info->flash_size_bytes = 0U;
        return status;
    }
    return SWD_STATUS_OK;
}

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
static SWD_Status_t Target_Erase(void *context, Target_FlashEraseMode_t mode,
                                 uint32_t address, uint32_t size)
{
    (void)context;

    switch (mode)
    {
        case TARGET_FLASH_ERASE_MASS:
            return STM32G0_Flash_MassErase();

        case TARGET_FLASH_ERASE_RANGE:
            return STM32G0_Flash_EraseRange((const STM32G0_FlashContext_t *)context, address, size);

        default:
            return SWD_STATUS_INVALID_PARAM;
    }
}
static SWD_Status_t Target_Program(void *context, uint32_t address,
                                   const uint8_t *data, uint32_t size_bytes)
{
    if ((data == NULL) || ((size_bytes % sizeof(uint32_t)) != 0U))
        return SWD_STATUS_INVALID_PARAM;
    return STM32G0_Flash_Program((const STM32G0_FlashContext_t *)context,
                                 address, (const uint32_t *)data,
                                 size_bytes / sizeof(uint32_t));
}
static SWD_Status_t Target_Verify(void *context, uint32_t address,
                                  const uint8_t *data, uint32_t size_bytes,
                                  uint32_t *mismatches)
{
    if ((data == NULL) || ((size_bytes % sizeof(uint32_t)) != 0U))
        return SWD_STATUS_INVALID_PARAM;
    return STM32G0_Flash_Verify((const STM32G0_FlashContext_t *)context,
                                address, (const uint32_t *)data,
                                size_bytes / sizeof(uint32_t), mismatches);
}

static const Target_FlashOps_t s_stm32g0_flash_ops =
{
    .read_identity = Target_ReadIdentity,
    .unlock = Target_Unlock,
    .lock = Target_Lock,
    .erase = Target_Erase,
    .program = Target_Program,
    .verify = Target_Verify
};

const Target_Flash_t STM32G0_FlashTarget =
{
    .vendor_id = TARGET_PACKAGE_VENDOR_STMICROELECTRONICS,
    .family_id = TARGET_PACKAGE_FAMILY_STM32G0,
    .algorithm_id = TARGET_PACKAGE_ALGORITHM_STM32G0,
    .program_unit_bytes = STM32G0_FLASH_PROGRAM_UNIT,
    .program_alignment_bytes = STM32G0_FLASH_PROGRAM_UNIT,
    .max_program_bytes = 1024U,
    .erase_value = 0xFFU,
    .program_mode = TARGET_FLASH_PROGRAM_STANDARD,
    .flash_start = STM32G0_FLASH_START,
    .flash_size = STM32G0_FLASH_MAX_SIZE_BYTES,
    .sram_start = STM32G0_SRAM_START,
    .sram_size = STM32G0_SRAM_SIZE_BYTES,
    .erase_unit_bytes = STM32G0_FLASH_ERASE_UNIT,
    .capabilities = TARGET_CAP_SWD | TARGET_CAP_MASS_ERASE |
                    TARGET_CAP_PAGE_ERASE | TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                    TARGET_CAP_VERIFY,
    .program_flags = TARGET_FLASH_FLAG_REQUIRES_ERASED,
    .ops = &s_stm32g0_flash_ops,
    .context = &s_stm32g0_flash_context
};
