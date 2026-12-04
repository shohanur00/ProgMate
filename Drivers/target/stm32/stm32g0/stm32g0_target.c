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
typedef struct
{
    uint32_t device_id;
    uint32_t flash_size_bytes;
    uint32_t sram_size_bytes;
    uint32_t max_flash_bytes;
    STM32G0_BankLayout_t bank_layout;
    uint32_t page_size_bytes;
} STM32G0_DeviceInfo_t;

/*
 * STM32G030x6: 32-Kbyte Flash, 8-Kbyte SRAM.
 * Citation: DS12991 Rev 6, Table 1, Section 3.4 and Section 7;
 * RM0454 Rev 5, Table 6 and Section 3.2.
 *
 * STM32G030x8: 64-Kbyte Flash, 8-Kbyte SRAM.
 * Citation: DS12991 Rev 6, Table 1, Section 3.4 and Section 7;
 * RM0454 Rev 5, Table 6 and Section 3.2.
 *
 * DBGMCU_IDCODE DEV_ID 0x466:
 * RM0454 Rev 5, Section 29.10.1, Table 155.
 */
#define STM32G0_DEVICE_ROW(name, id, sram, flash, page) \
    { (id), (flash), (sram), (flash), \
      STM32G0_BANK_LAYOUT_SINGLE, (page) },

static const STM32G0_DeviceInfo_t s_stm32g0_devices[] =
{
    STM32G0_DEVICE_GEOMETRY_LIST(STM32G0_DEVICE_ROW)
};

#undef STM32G0_DEVICE_ROW

#define STM32G0_DEVICE_COUNT \
    ((uint32_t)(sizeof(s_stm32g0_devices) / sizeof(s_stm32g0_devices[0])))

/*
 * Every table row must fit within the descriptor maxima and use the
 * descriptor's erase unit. The device geometry list also drives the
 * compile-time maximum expressions in stm32g0_target.h.
 */
#define STM32G0_ASSERT_ROW(name, id, sram, flash, page) \
    _Static_assert((flash) <= STM32G0_FLASH_MAX_SIZE_BYTES, \
                   #name " Flash exceeds descriptor maximum"); \
    _Static_assert((sram) <= STM32G0_SRAM_SIZE_BYTES, \
                   #name " SRAM exceeds descriptor maximum"); \
    _Static_assert((page) == STM32G0_FLASH_ERASE_UNIT, \
                   #name " page size differs from descriptor erase unit");

STM32G0_DEVICE_GEOMETRY_LIST(STM32G0_ASSERT_ROW)
#undef STM32G0_ASSERT_ROW

#define STM32G0_DEVICE_COUNT \
    ((uint32_t)(sizeof(s_stm32g0_devices) / sizeof(s_stm32g0_devices[0])))

static STM32G0_FlashContext_t s_stm32g0_flash_context = {0};

static void Target_ResetRuntimeSelection(STM32G0_FlashContext_t *context)
{
    if (context == NULL) { return; }

    context->flash_size_bytes = 0U;
    context->max_flash_bytes = 0U;
    context->sram_size_bytes = 0U;
    context->page_size_bytes = 0U;
    context->bank_layout = STM32G0_BANK_LAYOUT_UNKNOWN;
}

static const STM32G0_DeviceInfo_t *Target_FindDeviceConfiguration(
    uint32_t device_id, uint32_t flash_size_bytes)
{
    for (uint32_t i = 0U; i < STM32G0_DEVICE_COUNT; i++)
    {
        const STM32G0_DeviceInfo_t *device = &s_stm32g0_devices[i];

        if (device->device_id != device_id) { continue; }

        if (device->flash_size_bytes == flash_size_bytes)
        {
            return device;
        }
    }

    return NULL;
}

static SWD_Status_t Target_ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    SWD_Status_t status;
    uint32_t flash_size_kb = 0U;
    uint32_t detected_flash_size_bytes;
    const STM32G0_DeviceInfo_t *device;
    STM32G0_FlashContext_t *flash_context = (STM32G0_FlashContext_t *)context;

    if ((info == NULL) || (flash_context == NULL))
        { return SWD_STATUS_INVALID_PARAM; }

    /* A failed re-probe must never retain any previous device limits. */
    Target_ResetRuntimeSelection(flash_context);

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

    info->device_id = info->dbg_idcode & 0x0FFFUL;
    info->revision_id = (info->dbg_idcode >> 16U) & 0xFFFFUL;
    detected_flash_size_bytes = (flash_size_kb & 0xFFFFUL) * 1024UL;

    device = Target_FindDeviceConfiguration(info->device_id,
                                            detected_flash_size_bytes);
    if (device == NULL)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((detected_flash_size_bytes == 0U) ||
        (detected_flash_size_bytes > device->max_flash_bytes))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    /*
     * Install the selected device limits before validating its detected
     * capacity. SetSize deliberately has no global STM32G0 size assumptions.
     */
    flash_context->max_flash_bytes = device->max_flash_bytes;
    flash_context->sram_size_bytes = device->sram_size_bytes;
    flash_context->page_size_bytes = device->page_size_bytes;
    flash_context->bank_layout = device->bank_layout;

    status = STM32G0_Flash_SetSize(flash_context, detected_flash_size_bytes);
    if (status != SWD_STATUS_OK)
    {
        Target_ResetRuntimeSelection(flash_context);
        return status;
    }

    info->flash_size_bytes = detected_flash_size_bytes;
    info->sram_start_address = STM32G0_SRAM_START;
    info->sram_size_bytes = device->sram_size_bytes;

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
