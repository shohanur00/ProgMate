#ifndef STM32G0_FLASH_H
#define STM32G0_FLASH_H

/**
 * @file    stm32g0_flash.h
 * @brief   STM32G0 Flash controller driver over SWD MEM-AP.
 *
 * Runs on the programmer and controls the Flash controller of the target
 * (base 0x40022000) through MEM-AP reads and writes. It does not touch any
 * programmer peripheral.
 *
 * Preconditions for every function in this module:
 *   1. DPIDR has been read (first access after the line reset).
 *   2. Debug and System power-up has been requested and acknowledged.
 *   3. SWD_Mem_Init() has been called.
 *   4. The target core is halted.
 *
 * Typical programming sequence:
 *   STM32G0_Flash_Unlock();
 *   STM32G0_Flash_MassErase();
 *   STM32G0_Flash_Program(&context, ...); (one or more calls)
 *   STM32G0_Flash_Lock();
 *   STM32G0_Flash_Verify(&context, ...);
 *
 * Target limits:
 *   - Runtime Flash capacity is stored in STM32G0_FlashContext_t, not in
 *     module-global state. Each target instance must own its context.
 *   - STM32G0_Flash_SetSize() requires a selected device context containing
 *     non-zero max_flash_bytes, page_size_bytes, and a known bank layout.
 *     It accepts only non-zero page-size multiples within max_flash_bytes.
 *   - Any address range outside the active Flash size is rejected with
 *     SWD_STATUS_INVALID_PARAM before anything is written.
 *
 * Common status codes (see swd_types.h for the complete list):
 *   SWD_STATUS_OK             operation completed
 *   SWD_STATUS_INVALID_PARAM  NULL pointer, bad alignment, or range outside Flash
 *   SWD_STATUS_FAULT          Flash locked, or the controller reported an error flag
 *   SWD_STATUS_WAIT           Flash controller busy at the start of the operation
 *   SWD_STATUS_TIMEOUT        controller still busy after the polling limit
 *   Any SWD transfer error (NO_ACK, PARITY, ...) is passed through unchanged.
 */

#include <stdint.h>
#include "../../../swd/swd_types.h"


/* --------------------------------------------------------------------------
 * Runtime geometry
 * -------------------------------------------------------------------------- */
typedef enum
{
    STM32G0_BANK_LAYOUT_UNKNOWN = 0,
    STM32G0_BANK_LAYOUT_SINGLE,
    STM32G0_BANK_LAYOUT_DUAL
} STM32G0_BankLayout_t;

typedef struct
{
    /* Runtime capacity detected from the target's Flash-size register. */
    uint32_t flash_size_bytes;

    /* Limits and geometry copied from the selected immutable device entry. */
    uint32_t max_flash_bytes;
    uint32_t sram_size_bytes;
    uint32_t page_size_bytes;
    STM32G0_BankLayout_t bank_layout;
} STM32G0_FlashContext_t;


/**
 * @brief Set the detected Flash capacity for this target instance.
 * @param context Target-owned runtime context.
 * @param bytes Flash capacity in bytes; must be a non-zero multiple of the
 *              selected context page_size_bytes and not greater than
 *              context->max_flash_bytes. Device limits must be populated first.
 * @retval SWD_STATUS_OK            size accepted
 * @retval SWD_STATUS_INVALID_PARAM missing device limits or unsupported size;
 *                                  previous Flash capacity is retained
 */
SWD_Status_t STM32G0_Flash_SetSize(STM32G0_FlashContext_t *context, uint32_t bytes);


/* --------------------------------------------------------------------------
 * Lock / unlock
 * -------------------------------------------------------------------------- */

/**
 * @brief  Unlock the Flash controller (key sequence on FLASH_KEYR).
 *
 * Does nothing if the controller is already unlocked. A wrong key sequence
 * keeps the controller locked until the next reset, so exactly two keys are
 * written.
 *
 * @retval SWD_STATUS_OK        unlocked (or already unlocked)
 * @retval SWD_STATUS_HW_ERROR  the LOCK bit is still set after the key sequence
 */
SWD_Status_t STM32G0_Flash_Unlock(void);

/**
 * @brief  Lock the Flash controller again (sets the LOCK bit).
 *
 * Call this after programming, also on the error path, so the target Flash is
 * not left writable.
 */
SWD_Status_t STM32G0_Flash_Lock(void);


/* --------------------------------------------------------------------------
 * Erase
 * -------------------------------------------------------------------------- */

/**
 * @brief  Erase the whole user Flash.
 *
 * The Flash must be unlocked. Stale status flags are cleared first. On return
 * the erase-request bit is cleared again, also after an error.
 *
 * @retval SWD_STATUS_OK       erase finished without error flags
 * @retval SWD_STATUS_FAULT    Flash locked, or an error flag was set
 * @retval SWD_STATUS_WAIT     controller was already busy
 * @retval SWD_STATUS_TIMEOUT  controller did not become idle in time
 */
SWD_Status_t STM32G0_Flash_MassErase(void);

/**
 * @brief Erase a page-aligned range using the selected target's runtime geometry.
 *
 * This implementation currently accepts single-bank targets only. Dual-bank
 * layouts are rejected until bank-relative PNB/BKER handling is implemented.
 *
 * @param context Target-owned runtime geometry and detected Flash capacity.
 * @param address First Flash address; offset from Flash base must be page aligned.
 * @param size Number of bytes; must be a non-zero page-size multiple.
 */
SWD_Status_t STM32G0_Flash_EraseRange(const STM32G0_FlashContext_t *context,
                                      uint32_t address, uint32_t size);


/* --------------------------------------------------------------------------
 * Program
 * -------------------------------------------------------------------------- */

/**
 * @brief  Program words into erased Flash.
 *
 * The Flash is programmed in aligned 64-bit double-words. A double-word whose
 * two words are both 0xFFFFFFFF is skipped, because erased Flash already reads
 * as 0xFF. Use STM32G0_Flash_Verify() afterwards to confirm the result.
 *
 * @param address  start address in Flash, must be 8-byte aligned
 * @param data     words to program (little-endian, as read by the target)
 * @param words    number of 32-bit words, must be even
 *
 * Preconditions: Flash unlocked and the target area erased (blank).
 *
 * @retval SWD_STATUS_OK            all double-words programmed
 * @retval SWD_STATUS_INVALID_PARAM NULL data, bad alignment, odd word count, or
 *                                  range outside Flash
 * @retval SWD_STATUS_FAULT         Flash locked, or a programming error flag
 *                                  was set (the double-word is not retried)
 * @retval SWD_STATUS_WAIT          controller was already busy
 * @retval SWD_STATUS_TIMEOUT       controller did not become idle in time
 */
SWD_Status_t STM32G0_Flash_Program(const STM32G0_FlashContext_t *context,
                                   uint32_t address, const uint32_t *data, uint32_t words);


/* --------------------------------------------------------------------------
 * Verify / blank check
 * -------------------------------------------------------------------------- */

/**
 * @brief  Compare Flash contents with a buffer.
 *
 * Reads the target Flash with block transfers. Works with the Flash locked.
 *
 * @param address     start address in Flash, must be 4-byte aligned
 * @param data        expected contents
 * @param words       number of 32-bit words to compare
 * @param mismatches  [out] number of words that differ from data
 *
 * A mismatch is not an error: the function returns SWD_STATUS_OK and the
 * caller must check *mismatches. It is only valid when the status is OK.
 *
 * @retval SWD_STATUS_OK            comparison finished
 * @retval SWD_STATUS_INVALID_PARAM NULL pointer or range outside Flash
 * @retval other                    SWD transfer error while reading
 */
SWD_Status_t STM32G0_Flash_Verify(const STM32G0_FlashContext_t *context,
                                  uint32_t address, const uint32_t *data,
                                  uint32_t words, uint32_t *mismatches);

/**
 * @brief  Count the words that are not erased.
 *
 * @param address    start address in Flash, must be 4-byte aligned
 * @param words      number of 32-bit words to check
 * @param non_blank  [out] number of words that are not 0xFFFFFFFF
 *
 * Valid only when the returned status is SWD_STATUS_OK.
 *
 * @retval SWD_STATUS_OK            check finished
 * @retval SWD_STATUS_INVALID_PARAM NULL pointer or range outside Flash
 * @retval other                    SWD transfer error while reading
 */
SWD_Status_t STM32G0_Flash_BlankCheck(const STM32G0_FlashContext_t *context,
                                      uint32_t address, uint32_t words, uint32_t *non_blank);

#endif /* STM32G0_FLASH_H */