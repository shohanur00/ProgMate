#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4_target.h"
#include "stm32f4_flash.h"
#include "../../../swd/swd.h"
#include "../../../swd/mem/swd_mem.h"

#define STM32F4_DBGMCU_IDCODE_ADDRESS  0xE0042000UL
#define STM32F4_FLASH_SIZE_WORD_ADDRESS 0x1FFF7A20UL
#define CORTEX_M_CPUID_ADDRESS         0xE000ED00UL

#define STM32F4_DEVICE_ID_MASK          0x0FFFUL
#define STM32F4_DEVICE_ID_F405_F407    0x0413UL
#define STM32F4_DEVICE_ID_F446         0x0421UL
#define STM32F4_DEVICE_ID_F401_BC      0x0423UL
#define STM32F4_DEVICE_ID_F401_DE      0x0433UL
#define STM32F4_DEVICE_ID_F411         0x0431UL
#define STM32F4_DEVICE_ID_F412         0x0441UL

#define STM32F4_FLASH_128KB            (128UL * 1024UL)
#define STM32F4_FLASH_256KB            (256UL * 1024UL)
#define STM32F4_FLASH_384KB            (384UL * 1024UL)
#define STM32F4_FLASH_512KB            (512UL * 1024UL)
#define STM32F4_FLASH_1MB              (1024UL * 1024UL)

/*
 * Common single-bank STM32F4 sector layout used by Groups A and B:
 * 4 x 16 KB, 1 x 64 KB, followed by 128 KB sectors.
 * The runtime Flash capacity determines how many entries are active.
 */
static const STM32F4_FlashSector_t s_stm32f4_sectors[] =
{
    {0x08000000UL,  16UL * 1024UL,  0U},
    {0x08004000UL,  16UL * 1024UL,  1U},
    {0x08008000UL,  16UL * 1024UL,  2U},
    {0x0800C000UL,  16UL * 1024UL,  3U},
    {0x08010000UL,  64UL * 1024UL,  4U},
    {0x08020000UL, 128UL * 1024UL,  5U},
    {0x08040000UL, 128UL * 1024UL,  6U},
    {0x08060000UL, 128UL * 1024UL,  7U},
    {0x08080000UL, 128UL * 1024UL,  8U},
    {0x080A0000UL, 128UL * 1024UL,  9U},
    {0x080C0000UL, 128UL * 1024UL, 10U},
    {0x080E0000UL, 128UL * 1024UL, 11U}
};

/*
 * Mutable runtime geometry: read_identity() selects the supported device
 * and sets the actual Flash capacity and active sector count before any
 * erase/program operation can run.
 */
static STM32F4_FlashGeometry_t s_stm32f4_geometry =
{
    .flash_start = STM32F4_FLASH_START,
    .flash_size = 0U,
    .sectors = s_stm32f4_sectors,
    .sector_count = 0U
};

static uint32_t Target_GetMaximumFlashSize(uint32_t device_id)
{
    switch (device_id)
    {
        /* Group A: F401, F411 and F446 share the same sector pattern. */
        case STM32F4_DEVICE_ID_F401_BC:
        case STM32F4_DEVICE_ID_F401_DE:
        case STM32F4_DEVICE_ID_F411:
        case STM32F4_DEVICE_ID_F446:
            return STM32F4_FLASH_512KB;

        /* Group B: F405/F407 and F412 use the same extended pattern. */
        case STM32F4_DEVICE_ID_F405_F407:
        case STM32F4_DEVICE_ID_F412:
            return STM32F4_FLASH_1MB;

        default:
            return 0U;
    }
}

static bool Target_IsFlashSizeSupported(uint32_t device_id, uint32_t size_bytes)
{
    switch (device_id)
    {
        case STM32F4_DEVICE_ID_F401_BC:
            return (size_bytes == STM32F4_FLASH_128KB) ||
                   (size_bytes == STM32F4_FLASH_256KB);

        case STM32F4_DEVICE_ID_F401_DE:
            return (size_bytes == STM32F4_FLASH_256KB) ||
                   (size_bytes == STM32F4_FLASH_384KB) ||
                   (size_bytes == STM32F4_FLASH_512KB);

        case STM32F4_DEVICE_ID_F411:
        case STM32F4_DEVICE_ID_F446:
            return (size_bytes == STM32F4_FLASH_256KB) ||
                   (size_bytes == STM32F4_FLASH_512KB);

        case STM32F4_DEVICE_ID_F405_F407:
        case STM32F4_DEVICE_ID_F412:
            return (size_bytes == STM32F4_FLASH_512KB) ||
                   (size_bytes == STM32F4_FLASH_1MB);

        default:
            return false;
    }
}

static uint32_t Target_GetSectorCount(uint32_t flash_size_bytes)
{
    switch (flash_size_bytes)
    {
        case STM32F4_FLASH_128KB: return 5U;
        case STM32F4_FLASH_256KB: return 6U;
        case STM32F4_FLASH_384KB: return 7U;
        case STM32F4_FLASH_512KB: return 8U;
        case STM32F4_FLASH_1MB:   return 12U;
        default:                 return 0U;
    }
}

static SWD_Status_t Target_ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    SWD_Status_t status;
    uint32_t flash_size_word = 0U;
    uint32_t flash_size_kb;
    uint32_t device_id;
    uint32_t maximum_flash_size;
    uint32_t sector_count;
    STM32F4_FlashGeometry_t *geometry =
        (STM32F4_FlashGeometry_t *)context;

    if ((info == NULL) || (geometry == NULL))
        return SWD_STATUS_INVALID_PARAM;

    /* Invalidate the previous runtime selection before probing a new target. */
    geometry->flash_size = 0U;
    geometry->sector_count = 0U;

    info->dp_idcode = 0U;
    info->cpuid = 0U;
    info->dbg_idcode = 0U;
    info->device_id = 0U;
    info->revision_id = 0U;
    info->flash_size_bytes = 0U;
    info->sram_start_address = 0U;
    info->sram_size_bytes = 0U;

    status = SWD_ReadDPIDCODE(&info->dp_idcode);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Read32(CORTEX_M_CPUID_ADDRESS, &info->cpuid);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Read32(STM32F4_DBGMCU_IDCODE_ADDRESS, &info->dbg_idcode);
    if (status != SWD_STATUS_OK) return status;

    device_id = info->dbg_idcode & STM32F4_DEVICE_ID_MASK;
    info->device_id = device_id;
    info->revision_id = (info->dbg_idcode >> 16U) & 0xFFFFUL;
    /* Validate the contiguous system SRAM window; separate CCM is excluded. */
    switch (device_id)
    {
        case STM32F4_DEVICE_ID_F401_BC:
            info->sram_size_bytes = 64UL * 1024UL;
            break;
        case STM32F4_DEVICE_ID_F401_DE:
            info->sram_size_bytes = 96UL * 1024UL;
            break;
        case STM32F4_DEVICE_ID_F411:
        case STM32F4_DEVICE_ID_F446:
        case STM32F4_DEVICE_ID_F405_F407:
            info->sram_size_bytes = 128UL * 1024UL;
            break;
        case STM32F4_DEVICE_ID_F412:
            info->sram_size_bytes = 256UL * 1024UL;
            break;
        default:
            info->sram_size_bytes = 0U;
            break;
    }
    if (info->sram_size_bytes != 0U)
        info->sram_start_address = STM32F4_SRAM_START;

    maximum_flash_size = Target_GetMaximumFlashSize(device_id);
    if (maximum_flash_size == 0U)
        return SWD_STATUS_INVALID_PARAM;

    /*
     * The 16-bit Flash-size register is at 0x1FFF7A22.
     * Read its aligned word and extract the upper half-word.
     */
    status = SWD_Mem_Read32(STM32F4_FLASH_SIZE_WORD_ADDRESS, &flash_size_word);
    if (status != SWD_STATUS_OK) return status;

    flash_size_kb = (flash_size_word >> 16U) & 0xFFFFUL;
    info->flash_size_bytes = flash_size_kb * 1024UL;

    if ((info->flash_size_bytes > maximum_flash_size) ||
        !Target_IsFlashSizeSupported(device_id, info->flash_size_bytes))
    {
        info->flash_size_bytes = 0U;
        return SWD_STATUS_INVALID_PARAM;
    }

    sector_count = Target_GetSectorCount(info->flash_size_bytes);
    if ((sector_count == 0U) ||
        (sector_count > (uint32_t)(sizeof(s_stm32f4_sectors) /
                                   sizeof(s_stm32f4_sectors[0]))))
    {
        info->flash_size_bytes = 0U;
        return SWD_STATUS_INVALID_PARAM;
    }

    geometry->flash_size = info->flash_size_bytes;
    geometry->sector_count = sector_count;

    return SWD_STATUS_OK;
}

static SWD_Status_t Target_Unlock(void *context)
{
    (void)context;
    return STM32F4_Flash_Unlock();
}

static SWD_Status_t Target_Lock(void *context)
{
    (void)context;
    return STM32F4_Flash_Lock();
}

static SWD_Status_t Target_Erase(void *context, Target_FlashEraseMode_t mode,
                                 uint32_t address, uint32_t size)
{
    const STM32F4_FlashGeometry_t *geometry =
        (const STM32F4_FlashGeometry_t *)context;

    if (mode == TARGET_FLASH_ERASE_MASS)
        return STM32F4_Flash_MassErase();

    if (mode == TARGET_FLASH_ERASE_RANGE)
        return STM32F4_Flash_EraseRange(geometry, address, size);

    return SWD_STATUS_INVALID_PARAM;
}

static SWD_Status_t Target_Program(void *context, uint32_t address,
                                   const uint8_t *data, uint32_t size_bytes)
{
    if ((data == NULL) || ((size_bytes % sizeof(uint32_t)) != 0U))
        return SWD_STATUS_INVALID_PARAM;
    return STM32F4_Flash_Program(
        (const STM32F4_FlashGeometry_t *)context, address,
        (const uint32_t *)data, size_bytes / sizeof(uint32_t));
}

static SWD_Status_t Target_Verify(void *context, uint32_t address,
                                  const uint8_t *data, uint32_t size_bytes,
                                  uint32_t *mismatches)
{
    if ((data == NULL) || ((size_bytes % sizeof(uint32_t)) != 0U))
        return SWD_STATUS_INVALID_PARAM;
    return STM32F4_Flash_Verify(
        (const STM32F4_FlashGeometry_t *)context, address,
        (const uint32_t *)data, size_bytes / sizeof(uint32_t), mismatches);
}

static const Target_FlashOps_t s_stm32f4_flash_ops =
{
    .read_identity = Target_ReadIdentity,
    .unlock = Target_Unlock,
    .lock = Target_Lock,
    .erase = Target_Erase,
    .program = Target_Program,
    .verify = Target_Verify
};

const Target_Flash_t STM32F4_FlashTarget =
{
    .vendor_id = TARGET_PACKAGE_VENDOR_STMICROELECTRONICS,
    .family_id = TARGET_PACKAGE_FAMILY_STM32F4,
    .algorithm_id = TARGET_PACKAGE_ALGORITHM_STM32F4,
    .program_unit_bytes = STM32F4_FLASH_PROGRAM_UNIT,
    .program_alignment_bytes = STM32F4_FLASH_PROGRAM_UNIT,
    .max_program_bytes = 1024U,
    .erase_value = 0xFFU,
    .program_mode = TARGET_FLASH_PROGRAM_STANDARD,
    .flash_start = STM32F4_FLASH_START,
    .flash_size = STM32F4_FLASH_MAX_SIZE_BYTES,
    .sram_start = STM32F4_SRAM_START,
    .sram_size = STM32F4_SRAM_MAX_SIZE_BYTES,
    .erase_unit_bytes = STM32F4_FLASH_MIN_SECTOR_BYTES,
    .capabilities = TARGET_CAP_SWD | TARGET_CAP_MASS_ERASE | TARGET_CAP_PAGE_ERASE |
                    TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                    TARGET_CAP_VERIFY,
    .program_flags = TARGET_FLASH_FLAG_REQUIRES_ERASED,
    .ops = &s_stm32f4_flash_ops,
    .context = &s_stm32f4_geometry
};
