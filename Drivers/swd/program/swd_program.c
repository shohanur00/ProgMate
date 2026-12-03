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
#include "../../target/target_validation.h"
#include "../../target/target_registry.h"
#include "../../target/cortex_m/cortex_m_core.h"


/* Words handled per step in program and verify phases (1024 words = 4 KB). */
#define PROG_CHUNK_WORDS          512U

static SWD_Status_t ProgramImageWithErase(
    const Target_Flash_t *target, const uint32_t *image, uint32_t words,
    uint32_t *mismatches, SWD_Program_ProgressCb_t callback, void *context,
    Target_FlashEraseMode_t erase_mode, uint32_t erase_address, uint32_t erase_size,
    bool verify);

/**
 * @brief Program an in-memory firmware package after validating its metadata.
 * The package image is not copied; the engine programs directly from its array.
 */
SWD_Status_t SWD_Program_PackageWithProgress(
    const Target_ImagePackage_t *package,
    uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback,
    void *context,
    Target_ValidationReport_t *validation_report)
{
    Target_ValidationReport_t local_validation;
    Target_ValidationReport_t *validation = (validation_report != NULL) ? validation_report : &local_validation;
    const Target_Flash_t *target;
    SWD_Status_t status;

    if ((mismatches == NULL) || (package == NULL))
    {
        return SWD_STATUS_INVALID_PARAM;
    }
    *mismatches = 0xFFFFFFFFUL;

    /*
     * Resolve the Flash algorithm exclusively from package metadata.
     * No target-specific descriptor is supplied by the caller.
     */
    target = Target_Registry_Find(
        package->metadata.target_vendor_id,
        package->metadata.target_family_id,
        package->metadata.algorithm_id);

    if (target == NULL)
    {
        validation->result = TARGET_VALIDATION_REGISTRY_MISMATCH;
        validation->swd_status = SWD_STATUS_INVALID_PARAM;
        validation->actual.dp_idcode = 0U;
        validation->actual.cpuid = 0U;
        validation->actual.dbg_idcode = 0U;
        validation->actual.flash_size_bytes = 0U;
        return SWD_STATUS_INVALID_PARAM;
    }

    /* Validate all package and silicon data before any destructive operation. */
    status = Target_ValidatePackage(target, package, validation);
    if (status != SWD_STATUS_OK) return status;

    /* Confirm the core is halted before entering the unlock/erase path. */
    status = CortexM_Halt();
    if (status != SWD_STATUS_OK) return status;

    {
        const uint16_t flags = package->metadata.package_flags;
        const Target_FlashEraseMode_t erase_mode =
            ((flags & TARGET_PACKAGE_FLAG_PAGE_ERASE) != 0U) ?
            TARGET_FLASH_ERASE_RANGE : TARGET_FLASH_ERASE_MASS;
        const uint32_t image_size = package->metadata.image_size;
        const uint32_t erase_unit = target->erase_unit_bytes;
        const uint32_t erase_size =
            (erase_mode == TARGET_FLASH_ERASE_RANGE) ?
            (((image_size + erase_unit - 1U) / erase_unit) * erase_unit) : 0U;

        return ProgramImageWithErase(
            target, package->image, image_size / sizeof(uint32_t),
            mismatches, callback, context, erase_mode,
            target->flash_start, erase_size,
            ((flags & TARGET_PACKAGE_FLAG_VERIFY) != 0U));
    }
}

SWD_Status_t SWD_Program_Package(const Target_ImagePackage_t *package,
                                 uint32_t *mismatches,
                                 Target_ValidationReport_t *validation_report)
{
    return SWD_Program_PackageWithProgress(package, mismatches, NULL, NULL,
                                           validation_report);
}

static void Report(SWD_Program_ProgressCb_t cb, void *ctx,
                   SWD_Program_Phase_t phase, uint32_t done, uint32_t total)
{
    if (cb != NULL)
    {
        cb(phase, done, total, ctx);
    }
}

static bool Target_IsValid(const Target_Flash_t *target, bool verify)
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
            (ops->erase != NULL) && (ops->program != NULL) &&
            (!verify || (ops->verify != NULL)));
}

static SWD_Status_t ProgramImageWithErase(
    const Target_Flash_t *target, const uint32_t *image, uint32_t words,
    uint32_t *mismatches, SWD_Program_ProgressCb_t callback, void *context,
    Target_FlashEraseMode_t erase_mode, uint32_t erase_address, uint32_t erase_size,
    bool verify)
{
    const Target_FlashOps_t *ops;
    SWD_Status_t status;
    SWD_Status_t lock_status;
    uint32_t done;
    uint32_t chunk;
    uint32_t chunk_mismatches;
    uint32_t total_mismatches = 0U;
    uint32_t program_unit_words;
    uint32_t chunk_limit;

    if (!Target_IsValid(target, verify) || (image == NULL) || (mismatches == NULL) ||
        (words == 0U) || (target->program_unit_bytes == 0U) ||
        ((target->program_unit_bytes % sizeof(uint32_t)) != 0U) ||
        (((words * sizeof(uint32_t)) % target->program_unit_bytes) != 0U) ||
        (words > (target->flash_size / sizeof(uint32_t))))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    ops = target->ops;
    *mismatches = 0xFFFFFFFFUL;
    program_unit_words = target->program_unit_bytes / sizeof(uint32_t);
    chunk_limit = (PROG_CHUNK_WORDS / program_unit_words) * program_unit_words;
    if (chunk_limit == 0U) { return SWD_STATUS_INVALID_PARAM; }

    /* ---- Erase -------------------------------------------------------- */

    status = ops->unlock(target->context);
    if (status != SWD_STATUS_OK) { return status; }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 0U, 1U);

    status = ops->erase(target->context, erase_mode, erase_address, erase_size);
    if (status != SWD_STATUS_OK)
    {
        (void)ops->lock(target->context);
        return status;
    }

    Report(callback, context, SWD_PROGRAM_PHASE_ERASE, 1U, 1U);

    /* ---- Program (chunk by chunk) ------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, 0U, words);

    status = SWD_STATUS_OK;
    for (done = 0U; done < words; )
    {
        chunk = words - done;
        if (chunk > chunk_limit) { chunk = chunk_limit; }
        chunk -= (chunk % program_unit_words);

        status = ops->program(target->context,
                              target->flash_start + (done * sizeof(uint32_t)),
                              &image[done], chunk);
        if (status != SWD_STATUS_OK) { break; }

        done += chunk;
        Report(callback, context, SWD_PROGRAM_PHASE_PROGRAM, done, words);
    }

    /* Always attempt to lock, including after a programming error. */
    lock_status = ops->lock(target->context);
    if (status == SWD_STATUS_OK) { status = lock_status; }
    if (status != SWD_STATUS_OK) { return status; }

    if (!verify) { return SWD_STATUS_OK; }

    /* ---- Verify (chunk by chunk) -------------------------------------- */

    Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, 0U, words);

    for (done = 0U; done < words; )
    {
        chunk = words - done;
        if (chunk > chunk_limit) { chunk = chunk_limit; }

        status = ops->verify(target->context,
                             target->flash_start + (done * sizeof(uint32_t)),
                             &image[done], chunk, &chunk_mismatches);
        if (status != SWD_STATUS_OK) { return status; }

        total_mismatches += chunk_mismatches;
        done += chunk;
        Report(callback, context, SWD_PROGRAM_PHASE_VERIFY, done, words);
    }

    *mismatches = total_mismatches;
    return (total_mismatches == 0U) ? SWD_STATUS_OK : SWD_STATUS_VERIFY_FAIL;
}

SWD_Status_t SWD_Program_ImageWithProgress(const Target_Flash_t *target,
                                           const uint32_t *image, uint32_t words,
                                           uint32_t *mismatches,
                                           SWD_Program_ProgressCb_t callback,
                                           void *context)
{
    return ProgramImageWithErase(target, image, words, mismatches, callback, context,
                                 TARGET_FLASH_ERASE_MASS, 0U, 0U, true);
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
