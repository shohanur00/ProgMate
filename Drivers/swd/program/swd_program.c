/**
 * @file    swd_program.c
 * @brief   Program a complete image into the target Flash. API: see swd_program.h.
 *
 * Does not log. Progress goes to an optional callback.
 */

#include <stddef.h>

#include "swd_program.h"
#include "../flash/swd_flash.h"
#include "../mem/swd_mem.h"


/* --------------------------------------------------------------------------
 * Target constants
 * -------------------------------------------------------------------------- */

#define PROG_FLASH_START          0x08000000UL

/* Debug Halting Control and Status Register */
#define PROG_DHCSR                0xE000EDF0UL
#define PROG_DHCSR_RELEASE        0xA05F0000UL   /* DBGKEY, C_HALT and C_DEBUGEN cleared */

/* Application Interrupt and Reset Control Register */
#define PROG_AIRCR                0xE000ED0CUL
#define PROG_AIRCR_SYSRESETREQ    0x05FA0004UL   /* VECTKEY | SYSRESETREQ */


/* --------------------------------------------------------------------------
 * Tuning
 * -------------------------------------------------------------------------- */

/*
 * Words handled per step in the program and verify phases (1024 words = 4 KB).
 * Must be even so every chunk starts on a double-word boundary. It also sets
 * how often the progress callback is called.
 */
#define PROG_CHUNK_WORDS          1024U


/* --------------------------------------------------------------------------
 * Private helpers
 * -------------------------------------------------------------------------- */

static void Report(SWD_Program_ProgressCb_t cb, void *ctx,
                   SWD_Program_Phase_t phase, uint32_t done, uint32_t total)
{
    if (cb != NULL)
    {
        cb(phase, done, total, ctx);
    }
}


/* --------------------------------------------------------------------------
 * Programming
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Program_ImageWithProgress(const uint32_t *image, uint32_t words,
                                           uint32_t *mismatches,
                                           SWD_Program_ProgressCb_t callback,
                                           void *context)
{
    SWD_Status_t status;
    uint32_t done;
    uint32_t chunk;
    uint32_t chunk_mismatches;
    uint32_t total_mismatches = 0U;

    if ((image == NULL) || (mismatches == NULL) || (words == 0U) || ((words & 1U) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    *mismatches = 0xFFFFFFFFUL;         /* "not verified" until Verify has finished */

    /* ---- Erase -------------------------------------------------------- */

    status = SWD_Flash_Unlock();
    if (status != SWD_STATUS_OK) { return status; }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 0U, 1U);

    /*
     * Note: the image size is checked against the Flash size only inside
     * SWD_Flash_Program(), after this erase. An oversized image therefore
     * erases the target before it fails.
     */
    status = SWD_Flash_MassErase();
    if (status != SWD_STATUS_OK)
    {
        (void)SWD_Flash_Lock();
        return status;
    }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 1U, 1U);

    /* ---- Program (chunk by chunk) ------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, 0U, words);

    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > PROG_CHUNK_WORDS) { chunk = PROG_CHUNK_WORDS; }

        status = SWD_Flash_Program(PROG_FLASH_START + (done * 4UL), &image[done], chunk);
        if (status != SWD_STATUS_OK) { break; }

        Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, done + chunk, words);
    }

    (void)SWD_Flash_Lock();             /* lock on every path, also after an error */

    if (status != SWD_STATUS_OK) { return status; }

    /* ---- Verify (chunk by chunk) -------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, 0U, words);

    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > PROG_CHUNK_WORDS) { chunk = PROG_CHUNK_WORDS; }

        status = SWD_Flash_Verify(PROG_FLASH_START + (done * 4UL), &image[done], chunk,
                                  &chunk_mismatches);
        if (status != SWD_STATUS_OK) { return status; }

        total_mismatches += chunk_mismatches;

        Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, done + chunk, words);
    }

    *mismatches = total_mismatches;
    return SWD_STATUS_OK;
}


SWD_Status_t SWD_Program_Image(const uint32_t *image, uint32_t words, uint32_t *mismatches)
{
    return SWD_Program_ImageWithProgress(image, words, mismatches, NULL, NULL);
}


/* --------------------------------------------------------------------------
 * Run
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Program_RunTarget(void)
{
    SWD_Status_t status;

    status = SWD_Mem_Write32(PROG_DHCSR, PROG_DHCSR_RELEASE);
    if (status != SWD_STATUS_OK) { return status; }

    /* The target resets right after this write, so the answer may be lost. */
    (void)SWD_Mem_Write32(PROG_AIRCR, PROG_AIRCR_SYSRESETREQ);

    return SWD_STATUS_OK;
}