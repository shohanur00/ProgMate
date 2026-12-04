/**
 * @file    stm32g0_flash.c
 * @brief   STM32G0 Flash driver over SWD MEM-AP. API and rules: see stm32g0_flash.h.
 *
 * Register offsets and bit positions: checked against ST's cmsis_device_g0.
 * Base address and unlock keys: confirmed on hardware (STM32G030F6).
 * The G0F_ prefix avoids clashing with the FLASH_* macros of the programmer's
 * own CMSIS header (STM32G431).
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "stm32g0_flash.h"
#include "stm32g0_target.h"
#include "../../../swd/mem/swd_mem.h"
#include "../../../timecore/timecore.h"


/* --------------------------------------------------------------------------
 * Target constants
 * -------------------------------------------------------------------------- */

#define G0F_FLASH_START         STM32G0_FLASH_START


/* Flash controller registers */
#define G0F_REG_BASE            0x40022000UL
#define G0F_REG_KEYR            (G0F_REG_BASE + 0x08UL)
#define G0F_REG_SR              (G0F_REG_BASE + 0x10UL)
#define G0F_REG_CR              (G0F_REG_BASE + 0x14UL)

/* Unlock keys (must be written in this order) */
#define G0F_KEY1                0x45670123UL
#define G0F_KEY2                0xCDEF89ABUL

/* FLASH_CR bits */
#define G0F_CR_PG               (1UL << 0U)     /* programming        */
#define G0F_CR_PER              (1UL << 1U)     /* page erase         */
#define G0F_CR_PNB_MASK         (0x3FFUL << 3U) /* page number [12:3] */
#define G0F_CR_MER1             (1UL << 2U)     /* mass erase         */
#define G0F_CR_STRT             (1UL << 16U)    /* start erase        */
#define G0F_CR_LOCK             (1UL << 31U)    /* controller locked  */

/* FLASH_SR bits */
#define G0F_SR_EOP              (1UL << 0U)     /* end of operation   */
#define G0F_SR_BSY1             (1UL << 16U)    /* busy               */
#define G0F_SR_CFGBSY           (1UL << 18U)    /* program/erase config busy */

/* OPERR, PROGERR, WRPERR, PGAERR, SIZERR, PGSERR, MISERR, FASTERR, OPTVERR */
#define G0F_SR_ERR_MASK         0x000083FAUL


/* --------------------------------------------------------------------------
 * Tuning
 * -------------------------------------------------------------------------- */

/*
 * Time-based operation limits. A bounded poll ceiling is retained as a
 * fail-safe if the TimeCore interrupt/tick is unavailable.
 */
#define G0F_ERASE_TIMEOUT_MS    6000U
#define G0F_PROGRAM_TIMEOUT_MS  1000U
#define G0F_WAIT_MAX_POLLS      1000000U

/* Words read per block in Verify / BlankCheck (stack buffer, 256 bytes). */
#define G0F_READ_CHUNK_WORDS    64U


/* --------------------------------------------------------------------------
 * Private helpers
 * -------------------------------------------------------------------------- */

SWD_Status_t STM32G0_Flash_SetSize(STM32G0_FlashContext_t *context, uint32_t bytes)
{
    if ((context == NULL) || (bytes == 0U) ||
        (context->max_flash_bytes == 0U) ||
        (context->page_size_bytes == 0U) ||
        ((context->bank_layout != STM32G0_BANK_LAYOUT_SINGLE) &&
         (context->bank_layout != STM32G0_BANK_LAYOUT_DUAL)) ||
        (bytes > context->max_flash_bytes) ||
        ((bytes % context->page_size_bytes) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    context->flash_size_bytes = bytes;
    return SWD_STATUS_OK;
}


/* True if [address, address + words * 4) is word-aligned and inside the Flash. */
static bool Flash_RangeValid(const STM32G0_FlashContext_t *context,
                             uint32_t address, uint32_t words)
{
    uint32_t offset;

    if ((context == NULL) ||
        (context->flash_size_bytes == 0U) ||
        (context->max_flash_bytes == 0U) ||
        (context->flash_size_bytes > context->max_flash_bytes))
    {
        return false;
    }

    if ((address & 3UL) != 0U) { return false; }
    if (address < G0F_FLASH_START) { return false; }

    offset = address - G0F_FLASH_START;
    if (offset > context->flash_size_bytes) { return false; }

    /* Subtraction-based check avoids address + length overflow. */
    return (words <= ((context->flash_size_bytes - offset) / sizeof(uint32_t)));
}


/* Never modify FLASH_CR while BSY1/CFGBSY is asserted. */
static void Flash_ClearOperationIfIdle(void)
{
    uint32_t sr = 0U;
    if (SWD_Mem_Read32(G0F_REG_SR, &sr) != SWD_STATUS_OK) return;
    if ((sr & (G0F_SR_BSY1 | G0F_SR_CFGBSY)) != 0U) return;
    (void)SWD_Mem_Write32(G0F_REG_CR, 0U);
}


/* Wait until BSY1 and CFGBSY clear. The last FLASH_SR value is returned in *sr. */
static SWD_Status_t Flash_WaitIdle(uint32_t *sr, uint32_t timeout_ms)
{
    SWD_Status_t status;
    uint32_t start_tick;
    uint32_t polls = 0U;

    if (sr == NULL) { return SWD_STATUS_INVALID_PARAM; }

    start_tick = TimeCore_GetTick();

    for (;;)
    {
        status = SWD_Mem_Read32(G0F_REG_SR, sr);
        if (status != SWD_STATUS_OK) { return status; }

        if ((*sr & (G0F_SR_BSY1 | G0F_SR_CFGBSY)) == 0U) { return SWD_STATUS_OK; }

        if ((uint32_t)(TimeCore_GetTick() - start_tick) >= timeout_ms)
            { return SWD_STATUS_TIMEOUT; }

        if (++polls >= G0F_WAIT_MAX_POLLS)
            { return SWD_STATUS_TIMEOUT; }
    }
}


/*
 * Check the controller before an erase or program operation:
 *   - Flash must be unlocked        -> FAULT otherwise
 *   - controller must not be busy   -> WAIT otherwise
 *   - stale error/EOP flags are cleared (write 1 to clear) and re-read;
 *     error flags that survive the clear                     -> FAULT
 */
static SWD_Status_t Flash_Prepare(void)
{
    SWD_Status_t status;
    uint32_t cr = 0U;
    uint32_t sr = 0U;

    status = SWD_Mem_Read32(G0F_REG_CR, &cr);
    if (status != SWD_STATUS_OK) { return status; }

    if ((cr & G0F_CR_LOCK) != 0U) { return SWD_STATUS_FAULT; }

    status = SWD_Mem_Read32(G0F_REG_SR, &sr);
    if (status != SWD_STATUS_OK) { return status; }

    if ((sr & (G0F_SR_BSY1 | G0F_SR_CFGBSY)) != 0U) { return SWD_STATUS_WAIT; }

    if ((sr & (G0F_SR_ERR_MASK | G0F_SR_EOP)) != 0U)
    {
        status = SWD_Mem_Write32(G0F_REG_SR, sr & (G0F_SR_ERR_MASK | G0F_SR_EOP));
        if (status != SWD_STATUS_OK) { return status; }

        status = SWD_Mem_Read32(G0F_REG_SR, &sr);
        if (status != SWD_STATUS_OK) { return status; }

        if ((sr & G0F_SR_ERR_MASK) != 0U) { return SWD_STATUS_FAULT; }
    }

    return SWD_STATUS_OK;
}


/* --------------------------------------------------------------------------
 * Lock / unlock
 * -------------------------------------------------------------------------- */

SWD_Status_t STM32G0_Flash_Unlock(void)
{
    SWD_Status_t status;
    uint32_t cr = 0U;

    status = SWD_Mem_Read32(G0F_REG_CR, &cr);
    if (status != SWD_STATUS_OK) { return status; }

    if ((cr & G0F_CR_LOCK) == 0U) { return SWD_STATUS_OK; }     /* already unlocked */

    /* Exactly two keys: a wrong sequence keeps the controller locked until reset. */
    status = SWD_Mem_Write32(G0F_REG_KEYR, G0F_KEY1);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Mem_Write32(G0F_REG_KEYR, G0F_KEY2);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Mem_Read32(G0F_REG_CR, &cr);
    if (status != SWD_STATUS_OK) { return status; }

    return ((cr & G0F_CR_LOCK) == 0U) ? SWD_STATUS_OK : SWD_STATUS_HW_ERROR;
}


SWD_Status_t STM32G0_Flash_Lock(void)
{
    return SWD_Mem_Write32(G0F_REG_CR, G0F_CR_LOCK);
}


/* --------------------------------------------------------------------------
 * Erase
 * -------------------------------------------------------------------------- */

SWD_Status_t STM32G0_Flash_MassErase(void)
{
    SWD_Status_t status;
    uint32_t sr = 0U;

    status = Flash_Prepare();
    if (status != SWD_STATUS_OK) { return status; }

    /* Select mass erase first, then start it in a second write. */
    status = SWD_Mem_Write32(G0F_REG_CR, G0F_CR_MER1);
    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

    status = SWD_Mem_Write32(G0F_REG_CR, G0F_CR_MER1 | G0F_CR_STRT);
    if (status == SWD_STATUS_OK)
    {
        status = Flash_WaitIdle(&sr, G0F_ERASE_TIMEOUT_MS);
    }

    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

    status = SWD_Mem_Write32(G0F_REG_CR, 0U);              /* clear MER1 */
    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

    if ((sr & G0F_SR_ERR_MASK) != 0U)
    {
        (void)SWD_Mem_Write32(G0F_REG_SR, sr & G0F_SR_ERR_MASK);
        return SWD_STATUS_FAULT;
    }

    (void)SWD_Mem_Write32(G0F_REG_SR, G0F_SR_EOP);      /* clear end-of-operation flag */
    return SWD_STATUS_OK;
}


SWD_Status_t STM32G0_Flash_EraseRange(const STM32G0_FlashContext_t *context,
                                     uint32_t address, uint32_t size)
{
    SWD_Status_t status;
    uint32_t offset;
    uint32_t first_page;
    uint32_t page_count;
    uint32_t sr = 0U;
    uint32_t page_size;

    /*
     * This implementation only supports the single-bank page-number
     * encoding. Dual-bank erase requires bank-relative PNB/BKER handling.
     */
    if ((context == NULL) ||
        (context->flash_size_bytes == 0U) ||
        (context->max_flash_bytes == 0U) ||
        (context->flash_size_bytes > context->max_flash_bytes) ||
        (context->page_size_bytes == 0U) ||
        (context->page_size_bytes > context->max_flash_bytes) ||
        ((context->flash_size_bytes % context->page_size_bytes) != 0U) ||
        (context->bank_layout != STM32G0_BANK_LAYOUT_SINGLE) ||
        (size == 0U) ||
        (address < G0F_FLASH_START))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    page_size = context->page_size_bytes;
    offset = address - G0F_FLASH_START;

    if (((offset % page_size) != 0U) ||
        ((size % page_size) != 0U) ||
        (offset >= context->flash_size_bytes) ||
        (size > (context->flash_size_bytes - offset)))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    first_page = offset / page_size;
    page_count = size / page_size;

    /*
     * PNB is a 10-bit page number in the currently supported single-bank
     * implementation. Reject ranges that cannot be represented safely.
     */
    if ((first_page > (G0F_CR_PNB_MASK >> 3U)) ||
        (page_count == 0U) ||
        (page_count > ((G0F_CR_PNB_MASK >> 3U) - first_page + 1U)))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    for (uint32_t i = 0U; i < page_count; i++)
    {
        const uint32_t page = first_page + i;
        const uint32_t cr = G0F_CR_PER |
                            ((page << 3U) & G0F_CR_PNB_MASK);

        status = Flash_Prepare();
        if (status != SWD_STATUS_OK) { return status; }

        status = SWD_Mem_Write32(G0F_REG_CR, cr);
        if (status != SWD_STATUS_OK)
        {
            Flash_ClearOperationIfIdle();
            return status;
        }

        status = SWD_Mem_Write32(G0F_REG_CR, cr | G0F_CR_STRT);
        if (status == SWD_STATUS_OK)
        {
            status = Flash_WaitIdle(&sr, G0F_ERASE_TIMEOUT_MS);
        }

        if (status != SWD_STATUS_OK)
        {
            Flash_ClearOperationIfIdle();
            return status;
        }

        status = SWD_Mem_Write32(G0F_REG_CR, 0U);
        if (status != SWD_STATUS_OK)
        {
            Flash_ClearOperationIfIdle();
            return status;
        }

        if ((sr & G0F_SR_ERR_MASK) != 0U)
        {
            (void)SWD_Mem_Write32(G0F_REG_SR, sr & G0F_SR_ERR_MASK);
            return SWD_STATUS_FAULT;
        }

        (void)SWD_Mem_Write32(G0F_REG_SR, G0F_SR_EOP);
    }

    return SWD_STATUS_OK;
}


/* --------------------------------------------------------------------------
 * Program
 * -------------------------------------------------------------------------- */

/*
 * Program one aligned 64-bit double-word. PG is set for this double-word only
 * and always cleared again. The two words are written back to back in one
 * block transfer, as the Flash controller expects.
 */
static SWD_Status_t Flash_ProgramDW(uint32_t address,
                                    uint32_t lo,
                                    uint32_t hi)
{
    SWD_Status_t status;
    uint32_t sr = 0U;
    const uint32_t data[2] = { lo, hi };

    status = SWD_Mem_Write32(G0F_REG_CR, G0F_CR_PG);
    if (status != SWD_STATUS_OK) { Flash_ClearOperationIfIdle(); return status; }

    status = SWD_Mem_WriteBlock(address, data, 2U);

    if (status == SWD_STATUS_OK)
    {
        status = Flash_WaitIdle(&sr, G0F_PROGRAM_TIMEOUT_MS);
    }

    if (status != SWD_STATUS_OK)
    {
        /* Clear PG only if the controller has become idle. */
        Flash_ClearOperationIfIdle();
        return status;
    }

    if ((sr & G0F_SR_ERR_MASK) != 0U)
    {
        (void)SWD_Mem_Write32(G0F_REG_SR, sr & G0F_SR_ERR_MASK);
        status = SWD_STATUS_FAULT;
    }

    /* BSY is confirmed clear, so PG can now be safely cleared. */
    {
        SWD_Status_t cleanup_status = SWD_Mem_Write32(G0F_REG_CR, 0U);
        if (cleanup_status != SWD_STATUS_OK)
        {
            Flash_ClearOperationIfIdle();
            return cleanup_status;
        }
    }

    return status;
}


SWD_Status_t STM32G0_Flash_Program(const STM32G0_FlashContext_t *context,
                                   uint32_t address, const uint32_t *data, uint32_t words)
{
    SWD_Status_t status;

    if ((data == NULL) || ((address & 7UL) != 0U) || ((words & 1U) != 0U) ||
        !Flash_RangeValid(context, address, words))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    status = Flash_Prepare();
    if (status != SWD_STATUS_OK) { return status; }

    for (uint32_t i = 0U; i < words; i += 2U)
    {
        /*
         * Erased Flash already reads 0xFF. An all-0xFF double-word needs no
         * programming; Verify still checks the result.
         */
        if ((data[i] == 0xFFFFFFFFUL) && (data[i + 1U] == 0xFFFFFFFFUL))
        {
            continue;
        }

        status = Flash_ProgramDW(address + (i * 4UL), data[i], data[i + 1U]);
        if (status != SWD_STATUS_OK) { return status; }
    }

    return SWD_STATUS_OK;
}


/* --------------------------------------------------------------------------
 * Verify / blank check
 * -------------------------------------------------------------------------- */

SWD_Status_t STM32G0_Flash_Verify(const STM32G0_FlashContext_t *context,
                                  uint32_t address, const uint32_t *data,
                                  uint32_t words, uint32_t *mismatches)
{
    SWD_Status_t status;
    uint32_t buffer[G0F_READ_CHUNK_WORDS];
    uint32_t done;
    uint32_t chunk;

    if ((data == NULL) || (mismatches == NULL) || !Flash_RangeValid(context, address, words))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    *mismatches = 0U;

    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > G0F_READ_CHUNK_WORDS) { chunk = G0F_READ_CHUNK_WORDS; }

        status = SWD_Mem_ReadBlock(address + (done * 4UL), buffer, chunk);
        if (status != SWD_STATUS_OK) { return status; }

        for (uint32_t i = 0U; i < chunk; i++)
        {
            if (buffer[i] != data[done + i]) { (*mismatches)++; }
        }
    }

    return SWD_STATUS_OK;
}


SWD_Status_t STM32G0_Flash_BlankCheck(const STM32G0_FlashContext_t *context,
                                      uint32_t address, uint32_t words, uint32_t *non_blank)
{
    SWD_Status_t status;
    uint32_t buffer[G0F_READ_CHUNK_WORDS];
    uint32_t done;
    uint32_t chunk;

    if ((non_blank == NULL) || !Flash_RangeValid(context, address, words))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    *non_blank = 0U;

    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > G0F_READ_CHUNK_WORDS) { chunk = G0F_READ_CHUNK_WORDS; }

        status = SWD_Mem_ReadBlock(address + (done * 4UL), buffer, chunk);
        if (status != SWD_STATUS_OK) { return status; }

        for (uint32_t i = 0U; i < chunk; i++)
        {
            if (buffer[i] != 0xFFFFFFFFUL) { (*non_blank)++; }
        }
    }

    return SWD_STATUS_OK;
}