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
#define F4_WAIT_MAX_POLLS       1000000U
#define F4_READ_CHUNK_WORDS     64U

static bool Flash_RangeValid(const STM32F4_FlashGeometry_t *geometry,
                             uint32_t address,
                             uint32_t words)
{
    uint32_t offset;

    if ((geometry == NULL) || (geometry->flash_size == 0U) ||
        ((address & 3UL) != 0U) || (address < geometry->flash_start))
        return false;

    offset = address - geometry->flash_start;
    if (offset > geometry->flash_size) return false;

    return words <= ((geometry->flash_size - offset) / sizeof(uint32_t));
}

/* Never modify FLASH_CR while BSY is asserted. */
static void Flash_ClearOperationIfIdle(void)
{
    uint32_t sr = 0U;
    if (SWD_Mem_Read32(F4_FLASH_SR, &sr) != SWD_STATUS_OK) return;
    if ((sr & F4_SR_BSY) != 0U) return;
    (void)SWD_Mem_Write32(F4_FLASH_CR, 0U);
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
    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

    status = SWD_Mem_Write32(F4_FLASH_CR,
                             F4_CR_PSIZE_X32 | F4_CR_MER | F4_CR_STRT);
    if (status == SWD_STATUS_OK) status = Flash_WaitIdle(&sr, F4_ERASE_TIMEOUT_MS);

    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
    status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
    return Flash_CheckResult(sr);
}

/*
 * Generic range erase. The target supplies sector boundaries and hardware IDs.
 */
SWD_Status_t STM32F4_Flash_EraseRange(const STM32F4_FlashGeometry_t *geometry,
                                      uint32_t address,
                                      uint32_t size)
{
    SWD_Status_t status;
    uint32_t end;
    uint32_t flash_end;
    uint32_t sr = 0U;

    if ((geometry == NULL) || (geometry->sectors == NULL) ||
        (geometry->sector_count == 0U) || (size == 0U) ||
        (address < geometry->flash_start))
        return SWD_STATUS_INVALID_PARAM;

    flash_end = geometry->flash_start + geometry->flash_size;
    if ((flash_end < geometry->flash_start) ||
        (address >= flash_end) || (size > (flash_end - address)))
        return SWD_STATUS_INVALID_PARAM;
    end = address + size;

    status = Flash_Prepare();
    if (status != SWD_STATUS_OK) return status;

    for (uint32_t i = 0U; i < geometry->sector_count; ++i)
    {
        const STM32F4_FlashSector_t *sector = &geometry->sectors[i];
        uint32_t sector_end;

        if ((sector->size_bytes == 0U) ||
            (sector->start_address > (UINT32_MAX - sector->size_bytes)))
            return SWD_STATUS_INVALID_PARAM;
        sector_end = sector->start_address + sector->size_bytes;

        if ((address < sector_end) && (end > sector->start_address))
        {
            const uint32_t cr = F4_CR_PSIZE_X32 | F4_CR_SER |
                                (sector->hardware_id << F4_CR_SNB_SHIFT);
            status = SWD_Mem_Write32(F4_FLASH_CR, cr);
            if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
            status = SWD_Mem_Write32(F4_FLASH_CR, cr | F4_CR_STRT);
            if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
            status = Flash_WaitIdle(&sr, F4_ERASE_TIMEOUT_MS);
            if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
            status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
            if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
            status = Flash_CheckResult(sr);
            if (status != SWD_STATUS_OK) return status;
        }
    }
    status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
    if (status != SWD_STATUS_OK) Flash_ClearOperationIfIdle();
    return status;
}

SWD_Status_t STM32F4_Flash_Program(const STM32F4_FlashGeometry_t *geometry,
                                   uint32_t address,
                                   const uint32_t *data,
                                   uint32_t words)
{
    SWD_Status_t status;
    uint32_t sr = 0U;

    if ((data == NULL) || !Flash_RangeValid(geometry, address, words))
        return SWD_STATUS_INVALID_PARAM;

    for (uint32_t i = 0U; i < words; ++i)
    {
        if (data[i] == 0xFFFFFFFFUL) continue;

        status = Flash_Prepare();
        if (status != SWD_STATUS_OK) return status;

        status = SWD_Mem_Write32(F4_FLASH_CR, F4_CR_PSIZE_X32 | F4_CR_PG);
        if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

        status = SWD_Mem_Write32(address + (i * sizeof(uint32_t)), data[i]);
        if (status == SWD_STATUS_OK) status = Flash_WaitIdle(&sr, F4_PROGRAM_TIMEOUT_MS);

        if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }
        status = SWD_Mem_Write32(F4_FLASH_CR, 0U);
        if (status != SWD_STATUS_OK) return status;

        status = Flash_CheckResult(sr);
        if (status != SWD_STATUS_OK) return status;
    }
    return SWD_STATUS_OK;
}

SWD_Status_t STM32F4_Flash_Verify(const STM32F4_FlashGeometry_t *geometry,
                                  uint32_t address,
                                  const uint32_t *data,
                                  uint32_t words,
                                  uint32_t *mismatches)
{
    SWD_Status_t status;
    uint32_t buffer[F4_READ_CHUNK_WORDS];
    uint32_t done = 0U;

    if ((data == NULL) || (mismatches == NULL) ||
        !Flash_RangeValid(geometry, address, words))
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
