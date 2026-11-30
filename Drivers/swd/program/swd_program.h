#ifndef SWD_PROGRAM_H
#define SWD_PROGRAM_H

/**
 * @file    swd_program.h
 * @brief   Program a complete image into the target Flash over SWD.
 *
 * Top layer of the SWD stack. It combines the Flash driver (swd_flash) and the
 * memory access layer (swd_mem) into one operation and does not log anything.
 * Progress is reported through a callback, so the output can be a serial
 * port, an OLED, or nothing.
 *
 * Preconditions for every function in this module:
 *   1. DPIDR has been read (first access after the line reset).
 *   2. Debug and System power-up has been requested and acknowledged.
 *   3. SWD_Mem_Init() has been called.
 *   4. The target core is halted.
 *
 * Typical use:
 *   attach (connect, DPIDR, power-up, SWD_Mem_Init, halt)
 *   SWD_Program_ImageWithProgress(...)      check status AND *mismatches
 *   SWD_Program_RunTarget()
 *
 * Target limits (temporary):
 *   - The image is written at 0x08000000 (start of Flash).
 *   - The target Flash size is fixed in swd_flash.c (STM32G030F6, 32 KB).
 */

#include <stdint.h>
#include "../swd_types.h"


/* --------------------------------------------------------------------------
 * Programming
 * -------------------------------------------------------------------------- */

/**
 * @brief  Program a complete image at the start of the target Flash.
 *
 * Sequence: unlock, mass erase, program, lock, verify.
 * The Flash is locked again on every path, also after an error.
 *
 * @param image       image as little-endian 32-bit words
 * @param words       number of words, must be even and not zero
 *                    (the image is programmed in 64-bit double-words)
 * @param mismatches  [out] number of words that differ after programming
 *
 * @return SWD_STATUS_OK means the operations ran, NOT that the target holds
 *         the image. The caller must also check *mismatches == 0.
 *
 * *mismatches is set to 0xFFFFFFFF at the start ("not verified") and receives
 * the real count only when verify has finished. Any other status leaves it at
 * 0xFFFFFFFF.
 *
 * @retval SWD_STATUS_OK             all phases finished; check *mismatches
 * @retval SWD_STATUS_INVALID_PARAM  NULL pointer, zero or odd word count
 * @retval other                     error of the failing phase (Flash locked,
 *                                   FAULT, WAIT, TIMEOUT, SWD transfer error)
 *
 * Warning: the mass erase runs before the image size is checked against the
 * Flash size. An image that is too large erases the target and then fails
 * with INVALID_PARAM. Check the size before calling.
 */
SWD_Status_t SWD_Program_Image(const uint32_t *image, uint32_t words, uint32_t *mismatches);


/* --------------------------------------------------------------------------
 * Progress reporting
 * -------------------------------------------------------------------------- */

typedef enum
{
    SWD_PROGRAM_PHASE_ERASE = 0,
    SWD_PROGRAM_PHASE_PROGRAM,
    SWD_PROGRAM_PHASE_VERIFY
} SWD_Program_Phase_t;

/**
 * @brief  Progress callback.
 *
 * @param phase    current phase
 * @param done     work finished in this phase
 * @param total    total work of this phase
 * @param context  pointer given to SWD_Program_ImageWithProgress()
 *
 * Reported values:
 *   ERASE    (0, 1) before the erase, (1, 1) after it
 *   PROGRAM  (0, words) at the start, then (done, words) after each chunk
 *   VERIFY   (0, words) at the start, then (done, words) after each chunk
 * where a chunk is up to 1024 words.
 *
 * Called synchronously from inside the programming call, so it delays the
 * programming. Keep it short: a slow callback (for example a blocking serial
 * print) adds directly to the total time.
 */
typedef void (*SWD_Program_ProgressCb_t)(SWD_Program_Phase_t phase,
                                         uint32_t done, uint32_t total,
                                         void *context);

/**
 * @brief  Same as SWD_Program_Image(), but reports progress.
 *
 * @param callback  progress callback, may be NULL
 * @param context   passed unchanged to the callback
 */
SWD_Status_t SWD_Program_ImageWithProgress(const uint32_t *image, uint32_t words,
                                           uint32_t *mismatches,
                                           SWD_Program_ProgressCb_t callback,
                                           void *context);


/* --------------------------------------------------------------------------
 * Run
 * -------------------------------------------------------------------------- */

/**
 * @brief  Release the halted core and reset the target so it runs the new image.
 *
 * Writes DHCSR to release the core, then requests a system reset through
 * AIRCR. The target resets right after the second write, so its answer may be
 * lost; that result is ignored.
 *
 * @retval SWD_STATUS_OK  the release was written (the reset request is not
 *                        confirmed)
 * @retval other          the release write failed
 */
SWD_Status_t SWD_Program_RunTarget(void);

#endif /* SWD_PROGRAM_H */