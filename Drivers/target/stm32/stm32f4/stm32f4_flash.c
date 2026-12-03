#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4_flash.h"
#include "stm32f4_target.h"
#include "../../../swd/mem/swd_mem.h"
#include "../../../timecore/timecore.h"

#define F4_FLASH_REG_BASE       0x40023C00UL
#define F4_FLASH_KEYR           (F4_FLASH_REG_BASE + 0x04UL)
#define F4_FLASH_SR             (F4_FLASH_REG_BASE + 0x0CUL)
#define F4_FLASH_CR             (F4_FLASH_REG_BASE + 0x10UL)

#define F4_KEY1                 0x45670123UL
#define F4_KEY2                 0xCDEF89ABUL

#define F4_CR_PG                (1UL << 0U)
#define F4_CR_SER               (1UL << 1U)
#define F4_CR_MER               (1UL << 2U)
#define F4_CR_SNB_SHIFT         3U
#define F4_CR_SNB_MASK          (0xFUL << F4_CR_SNB_SHIFT)
#define F4_CR_PSIZE_X32         (2UL << 8U)
#define F4_CR_STRT              (1UL << 16U)
#define F4_CR_LOCK              (1UL << 31U)

#define F4_SR_EOP               (1UL << 0U)
#define F4_SR_OPERR             (1UL << 1U)
#define F4_SR_WRPERR            (1UL << 4U)
#define F4_SR_PGAERR            (1UL << 5U)
#define F4_SR_PGPERR            (1UL << 6U)
#define F4_SR_PGSERR            (1UL << 7U)
#define F4_SR_BSY               (1UL << 16U)
#define F4_SR_ERROR_MASK        (F4_SR_OPERR | F4_SR_WRPERR | F4_SR_PGAERR | \
                                 F4_SR_PGPERR | F4_SR_PGSERR)

#define F4_ERASE_TIMEOUT_MS     6000U
#define F4_PROGRAM_TIMEOUT_MS   1000U
#define F4_WAIT_MAX_POLLS       10000000U
#define F4_READ_CHUNK_WORDS     64U

static uint32_t s_flash_size = STM32F4_FLASH_SIZE_BYTES;

static bool Flash_RangeValid(uint32_t address, uint32_t words)
{
    uint32_t offset;

    if (((address & 3UL) != 0U) || (address < STM32F4_FLASH_START))
        return false;

    offset = address - STM32F4_FLASH_START;
    if (offset > s_flash_size) return false;

    return words <= ((s_flash_size - offset) / sizeof(uint32_t));
}

static SWD_Status_t Flash_WaitIdle(uint32_t *sr, uint32_t timeout_ms)
{
    SWD_Status_t status;
    uint32_t start_tick;
    uint32_t polls = 0U;

    if (sr == NULL) return SWD_STATUS_INVALID_PARAM;

    start_tick = TimeCore_GetTick();

    for (;;)
    {
        status = SWD_Mem_Read32(F4_FLASH_SR, sr);
        if (status != SWD_STATUS_OK) return status;
        if ((*sr & F4_SR_BSY) == 0U) return SWD_STATUS_OK;

        if ((uint32_t)(TimeCore_GetTick() - start_tick) >= timeout_ms)
            return SWD_STATUS_TIMEOUT;

        /* Failsafe if the TimeCore interrupt/tick is unavailable. */
        if (++polls >= F4_WAIT_MAX_POLLS)
            return SWD_STATUS_TIMEOUT;
    }
}

static SWD_Status_t Flash_Prepare(void)
{
    SWD_Status_t status;
    uint32_t cr = 0U;
    uint32_t sr = 0U;

    status = SWD_Mem_Read32(F4_FLASH_CR, &cr);
    if (status != SWD_STATUS_OK) return status;
    if ((cr & F4_CR_LOCK) != 0U) return SWD_STATUS_FAULT;

    status = SWD_Mem_Read32(F4_FLASH_SR, &sr);
    if (status != SWD_STATUS_OK) return status;
    if ((sr & F4_SR_BSY) != 0U) return SWD_STATUS_WAIT;

    if ((sr & (F4_SR_ERROR_MASK | F4_SR_EOP)) != 0U)
    {
        status = SWD_Mem_Write32(F4_FLASH_SR, sr & (F4_SR_ERROR_MASK | F4_SR_EOP));
        if (status != SWD_STATUS_OK) return status;

        status = SWD_Mem_Read32(F4_FLASH_SR, &sr);
        if (status != SWD_STATUS_OK) return status;
        if ((sr & F4_SR_ERROR_MASK) != 0U) return SWD_STATUS_FAULT;
    }
    return SWD_STATUS_OK;
}

static SWD_Status_t Flash_CheckResult(uint32_t sr)
{
    if ((sr & F4_SR_ERROR_MASK) != 0U)
    {
        (void)SWD_Mem_Write32(F4_FLASH_SR, sr & F4_SR_ERROR_MASK);
        return SWD_STATUS_FAULT;
    }
    if ((sr & F4_SR_EOP) != 0U)
        return SWD_Mem_Write32(F4_FLASH_SR, F4_SR_EOP);
    return SWD_STATUS_OK;
}

SWD_Status_t STM32F4_Flash_Unlock(void)
{
    SWD_Status_t status;
    uint32_t cr = 0U;

    status = SWD_Mem_Read32(F4_FLASH_CR, &cr);
    if (status != SWD_STATUS_OK) return status;
    if ((cr & F4_CR_LOCK) == 0U) return SWD_STATUS_OK;

    status = SWD_Mem_Write32(F4_FLASH_KEYR, F4_KEY1);
    if (status != SWD_STATUS_OK) return status;
    status = SWD_Mem_Write32(F4_FLASH_KEYR, F4_KEY2);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Read32(F4_FLASH_CR, &cr);
    if (status != SWD_STATUS_OK) return status;
    return ((cr & F4_CR_LOCK) == 0U) ? SWD_STATUS_OK : SWD_STATUS_HW_ERROR;
}

SWD_Status_t STM32F4_Flash_Lock(void)
{
    return SWD_Mem_Write32(F4_FLASH_CR, F4_CR_LOCK);
}

SWD_Status_t STM32F4_Flash_MassErase(void)
{
    SWD_Status_t status;
    uint32_t sr = 0U;

    status = Flash_Prepare();
    if (status != SWD_STATUS_OK) return status;

    /* RM0368: configure x32 parallelism, select mass erase, then start. */
    status = SWD_Mem_Write32(F4_FLASH_CR, F4_CR_PSIZE_X32 | F4_CR_MER);
    if (status != SWD_STATUS_OK) return status;

    status = SWD_Mem_Write32(F4_FLASH_CR,
                             F4_CR_PSIZE_X32 | F4_CR_MER | F4_CR_STRT);
    if (status == SWD_STATUS_OK) status = Flash_WaitIdle(&sr, F4_ERASE_TIMEOUT_MS);

    if (status != SWD_STATUS_OK) return status;
    status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
    if (status != SWD_STATUS_OK) return status;
    return Flash_CheckResult(sr);
}

/*
 * STM32F401xC sector map:
 * Sectors 0..3: 16 KB each; sector 4: 64 KB; sector 5: 128 KB.
 * Erase every sector intersecting the requested byte range.
 */
SWD_Status_t STM32F4_Flash_EraseRange(uint32_t address, uint32_t size)
{
    static const uint32_t sector_sizes[6] =
    {
        16UL * 1024UL, 16UL * 1024UL, 16UL * 1024UL, 16UL * 1024UL,
        64UL * 1024UL, 128UL * 1024UL
    };
    SWD_Status_t status;
    uint32_t offset;
    uint32_t end;
    uint32_t sector_start = 0U;
    uint32_t sr = 0U;

    if ((size == 0U) || (address < STM32F4_FLASH_START))
        return SWD_STATUS_INVALID_PARAM;

    offset = address - STM32F4_FLASH_START;
    if ((offset >= s_flash_size) || (size > (s_flash_size - offset)))
        return SWD_STATUS_INVALID_PARAM;
    end = offset + size;

    status = Flash_Prepare();
    if (status != SWD_STATUS_OK) return status;

    for (uint32_t sector = 0U; sector < 6U; ++sector)
    {
        const uint32_t sector_end = sector_start + sector_sizes[sector];

        if ((offset < sector_end) && (end > sector_start))
        {
            const uint32_t cr = F4_CR_PSIZE_X32 | F4_CR_SER |
                                (sector << F4_CR_SNB_SHIFT);

            status = SWD_Mem_Write32(F4_FLASH_CR, cr);
            if (status != SWD_STATUS_OK) return status;

            status = SWD_Mem_Write32(F4_FLASH_CR, cr | F4_CR_STRT);
            if (status != SWD_STATUS_OK) return status;

            status = Flash_WaitIdle(&sr, F4_ERASE_TIMEOUT_MS);
            if (status != SWD_STATUS_OK) return status;

            status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
            if (status != SWD_STATUS_OK) return status;

            status = Flash_CheckResult(sr);
            if (status != SWD_STATUS_OK) return status;
        }

        sector_start = sector_end;
        if (sector_start >= s_flash_size) break;
    }

    return SWD_Mem_Write32(F4_FLASH_CR, 0U);
}

SWD_Status_t STM32F4_Flash_Program(uint32_t address,
                                   const uint32_t *data,
                                   uint32_t words)
{
    SWD_Status_t status;
    uint32_t sr = 0U;

    if ((data == NULL) || !Flash_RangeValid(address, words))
        return SWD_STATUS_INVALID_PARAM;

    for (uint32_t i = 0U; i < words; ++i)
    {
        if (data[i] == 0xFFFFFFFFUL) continue;

        status = Flash_Prepare();
        if (status != SWD_STATUS_OK) return status;

        status = SWD_Mem_Write32(F4_FLASH_CR, F4_CR_PSIZE_X32 | F4_CR_PG);
        if (status != SWD_STATUS_OK) return status;

        status = SWD_Mem_Write32(address + (i * sizeof(uint32_t)), data[i]);
        if (status == SWD_STATUS_OK) status = Flash_WaitIdle(&sr, F4_PROGRAM_TIMEOUT_MS);

        if (status != SWD_STATUS_OK) return status;
        status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
        if (status != SWD_STATUS_OK) return status;

        status = Flash_CheckResult(sr);
        if (status != SWD_STATUS_OK) return status;
    }
    return SWD_STATUS_OK;
}

SWD_Status_t STM32F4_Flash_Verify(uint32_t address,
                                  const uint32_t *data,
                                  uint32_t words,
                                  uint32_t *mismatches)
{
    SWD_Status_t status;
    uint32_t buffer[F4_READ_CHUNK_WORDS];
    uint32_t done = 0U;

    if ((data == NULL) || (mismatches == NULL) ||
        !Flash_RangeValid(address, words))
        return SWD_STATUS_INVALID_PARAM;

    *mismatches = 0U;
    while (done < words)
    {
        uint32_t chunk = words - done;
        if (chunk > F4_READ_CHUNK_WORDS) chunk = F4_READ_CHUNK_WORDS;

        status = SWD_Mem_ReadBlock(address + (done * sizeof(uint32_t)),
                                   buffer, chunk);
        if (status != SWD_STATUS_OK) return status;

        for (uint32_t i = 0U; i < chunk; ++i)
            if (buffer[i] != data[done + i]) ++(*mismatches);

        done += chunk;
    }
    return SWD_STATUS_OK;
}
