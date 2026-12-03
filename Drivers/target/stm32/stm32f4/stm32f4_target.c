#include <stddef.h>
#include "stm32f4_target.h"
#include "stm32f4_flash.h"
#include "../../../swd/swd.h"
#include "../../../swd/mem/swd_mem.h"

#define STM32F4_DBGMCU_IDCODE_ADDRESS 0xE0042000UL
#define STM32F4_FLASH_SIZE_WORD_ADDRESS 0x1FFF7A20UL
#define CORTEX_M_CPUID_ADDRESS 0xE000ED00UL

static SWD_Status_t Target_ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    SWD_Status_t status;
    uint32_t flash_size_word = 0U;
    uint32_t flash_size_kb;

    (void)context;
    if (info == NULL) return SWD_STATUS_INVALID_PARAM;

    info->dp_idcode = 0U;
    info->cpuid = 0U;
    info->dbg_idcode = 0U;
    info->flash_size_bytes = 0U;

    status = SWD_ReadDPIDCODE(&info->dp_idcode);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Read32(CORTEX_M_CPUID_ADDRESS, &info->cpuid);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Read32(STM32F4_DBGMCU_IDCODE_ADDRESS, &info->dbg_idcode);
    if (status != SWD_STATUS_OK) return status;

    /*
     * F401 Flash-size register is a 16-bit value at 0x1FFF7A22.
     * Read the aligned containing word and extract its upper half-word.
     */
    status = SWD_Mem_Read32(STM32F4_FLASH_SIZE_WORD_ADDRESS, &flash_size_word);
    if (status != SWD_STATUS_OK) return status;

    flash_size_kb = (flash_size_word >> 16U) & 0xFFFFUL;
    info->flash_size_bytes = flash_size_kb * 1024UL;

    if ((info->flash_size_bytes == 0U) ||
        (info->flash_size_bytes > STM32F4_FLASH_MAX_SIZE_BYTES) ||
        ((info->flash_size_bytes % STM32F4_FLASH_MIN_SECTOR_BYTES) != 0U))
        return SWD_STATUS_INVALID_PARAM;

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
    (void)context;
    if (mode == TARGET_FLASH_ERASE_MASS)
        return STM32F4_Flash_MassErase();
    if (mode == TARGET_FLASH_ERASE_RANGE)
        return STM32F4_Flash_EraseRange(address, size);
    return SWD_STATUS_INVALID_PARAM;
}
static SWD_Status_t Target_Program(void *context, uint32_t address,
                                   const uint32_t *data, uint32_t words)
{
    (void)context;
    return STM32F4_Flash_Program(address, data, words);
}
static SWD_Status_t Target_Verify(void *context, uint32_t address,
                                  const uint32_t *data, uint32_t words,
                                  uint32_t *mismatches)
{
    (void)context;
    return STM32F4_Flash_Verify(address, data, words, mismatches);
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
    .flash_start = STM32F4_FLASH_START,
    .flash_size = STM32F4_FLASH_MAX_SIZE_BYTES,
    .sram_start = STM32F4_SRAM_START,
    .sram_size = STM32F4_SRAM_SIZE_BYTES,
    .erase_unit_bytes = STM32F4_FLASH_MIN_SECTOR_BYTES,
    .capabilities = TARGET_CAP_SWD | TARGET_CAP_MASS_ERASE | TARGET_CAP_PAGE_ERASE |
                    TARGET_CAP_READ_MEMORY | TARGET_CAP_WRITE_MEMORY |
                    TARGET_CAP_VERIFY,
    .ops = &s_stm32f4_flash_ops,
    .context = 0
};
