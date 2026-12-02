/**
 * @file    swd_program.c
 * @brief   Program a complete image through an MCU-independent target interface.
 *
 * Does not log. Progress goes to an optional callback.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "swd_program.h"
#include "../../target/package/target_package.h"
#include "../../target/target_flash.h"
#include "../../target/cortex_m/cortex_m_core.h"


/* Words handled per step in program and verify phases (1024 words = 4 KB). */
#define PROG_CHUNK_WORDS          1024U

/* CRC-32/IEEE (reflected polynomial 0xEDB88320). */
static uint32_t Target_Package_CRC32(const uint8_t *data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFFUL;
    uint32_t i;
    uint8_t bit;

    for (i = 0U; i < length; i++)
    {
        crc ^= data[i];
        for (bit = 0U; bit < 8U; bit++)
        {
            crc = (crc >> 1U) ^ ((crc & 1U) ? 0xEDB88320UL : 0UL);
        }
    }
    return crc ^ 0xFFFFFFFFUL;
}




/**
 * @brief Program an in-memory firmware package after validating its metadata.
 * The package image is not copied; the engine programs directly from its array.
 */
SWD_Status_t SWD_Program_Package(const Target_Flash_t *target,
                                 const Target_ImagePackage_t *package,
                                 uint32_t *mismatches)
{
    const Target_PackageHeader_t *meta;

    if ((target == NULL) || (package == NULL) ||
        (package->image == NULL) || (mismatches == NULL))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    meta = &package->metadata;
    if ((meta->magic != TARGET_PACKAGE_MAGIC) ||
        (meta->format_version != TARGET_PACKAGE_FORMAT_VERSION) ||
        (meta->header_size != TARGET_PACKAGE_HEADER_SIZE) ||
        (meta->image_size == 0U) ||
        ((meta->image_size % sizeof(uint32_t)) != 0U) ||
        (meta->image_size > meta->flash_size_bytes) ||
        (meta->flash_start_address != target->flash_start) ||
        (meta->flash_size_bytes != target->flash_size))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    if (Target_Package_CRC32((const uint8_t *)package->image,
                             meta->image_size) != meta->image_crc32)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    return SWD_Program_Image(target, package->image,
                             meta->image_size / sizeof(uint32_t),
                             mismatches);
}

static void Report(SWD_Program_ProgressCb_t cb, void *ctx,
                   SWD_Program_Phase_t phase, uint32_t done, uint32_t total)
{
    if (cb != NULL)
    {
        cb(phase, done, total, ctx);
    }
}

static bool Target_IsValid(const Target_Flash_t *target)
{
    const Target_FlashOps_t *ops;

    if ((target == NULL) || (target->ops == NULL) ||
        (target->flash_size == 0U) || ((target->flash_start & 3UL) != 0U) ||
        ((target->flash_size & 3UL) != 0U))
    {
        return false;
    }

    ops = target->ops;
    return ((ops->unlock != NULL) && (ops->lock != NULL) &&
            (ops->erase_all != NULL) && (ops->program != NULL) &&
            (ops->verify != NULL));
}

SWD_Status_t SWD_Program_ImageWithProgress(const Target_Flash_t *target,
                                           const uint32_t *image, uint32_t words,
                                           uint32_t *mismatches,
                                           SWD_Program_ProgressCb_t callback,
                                           void *context)
{
    const Target_FlashOps_t *ops;
    SWD_Status_t status;
    SWD_Status_t lock_status;
    uint32_t done;
    uint32_t chunk;
    uint32_t chunk_mismatches;
    uint32_t total_mismatches = 0U;

    if (!Target_IsValid(target) || (image == NULL) || (mismatches == NULL) ||
        (words == 0U) || ((words & 1U) != 0U) ||
        (words > (target->flash_size / sizeof(uint32_t))))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    ops = target->ops;
    *mismatches = 0xFFFFFFFFUL;

    /* ---- Erase -------------------------------------------------------- */

    status = ops->unlock(target->context);
    if (status != SWD_STATUS_OK) { return status; }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 0U, 1U);

    status = ops->erase_all(target->context);
    if (status != SWD_STATUS_OK)
    {
        (void)ops->lock(target->context);
        return status;
    }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 1U, 1U);

    /* ---- Program (chunk by chunk) ------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, 0U, words);

    status = SWD_STATUS_OK;
    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > PROG_CHUNK_WORDS) { chunk = PROG_CHUNK_WORDS; }

        status = ops->program(target->context,
                              target->flash_start + (done * sizeof(uint32_t)),
                              &image[done], chunk);
        if (status != SWD_STATUS_OK) { break; }

        Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, done + chunk, words);
    }

    /* Always attempt to lock, including after a programming error. */
    lock_status = ops->lock(target->context);
    if (status == SWD_STATUS_OK) { status = lock_status; }
    if (status != SWD_STATUS_OK) { return status; }

    /* ---- Verify (chunk by chunk) -------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, 0U, words);

    for (done = 0U; done < words; done += chunk)
    {
        chunk = words - done;
        if (chunk > PROG_CHUNK_WORDS) { chunk = PROG_CHUNK_WORDS; }

        status = ops->verify(target->context,
                             target->flash_start + (done * sizeof(uint32_t)),
                             &image[done], chunk, &chunk_mismatches);
        if (status != SWD_STATUS_OK) { return status; }

        total_mismatches += chunk_mismatches;
        Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, done + chunk, words);
    }

    *mismatches = total_mismatches;
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Program_Image(const Target_Flash_t *target,
                               const uint32_t *image, uint32_t words,
                               uint32_t *mismatches)
{
    return SWD_Program_ImageWithProgress(target, image, words, mismatches, NULL, NULL);
}

/* --------------------------------------------------------------------------
 * Run
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Program_RunTarget(void)
{
    SWD_Status_t status;

    status = CortexM_Run();
    if (status != SWD_STATUS_OK) { return status; }

    /* The target resets right after this request, so its response may be lost. */
    (void)CortexM_RequestSystemReset();

    return SWD_STATUS_OK;
}
