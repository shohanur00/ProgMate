#include <stdint.h>
#include <stdbool.h>

#include "../program/swd_program.h"
#include "../swd.h"
#include "target_image.h"

#include "logger/frontend/logger.h"



static bool s_program_test_done = false;

void SWD_TestProgramImage(void)
{
    SWD_Status_t status;
    uint32_t mismatches = 0U;
    Target_ValidationReport_t validation;

    if (s_program_test_done) 
    {
        return;
    }

    s_program_test_done = true;

    LOG_INFO(LOG_MODULE_SWD, "================================");
    LOG_INFO(LOG_MODULE_SWD, "PROGRAM IMAGE TEST: START");
    LOG_INFO(LOG_MODULE_SWD, "================================");

    /* Step 1: Validate image */
    if ((g_target_package.metadata.image_size == 0U) ||
        ((g_target_package.metadata.image_size & 7U) != 0U))
    {
        LOG_ERROR(LOG_MODULE_SWD, "Invalid image size");
        return;
    }

    LOG_INFO(LOG_MODULE_SWD,
             "Image size: %d bytes (%d words)",
             (unsigned long)g_target_package.metadata.image_size,
             (unsigned long)(g_target_package.metadata.image_size / 4U));

    /* Step 2: Connect to target */
    status = SWD_Connect();

    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD,
                  "Target connect: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target connect: PASS");

    /*
     * Step 3:
     * Halt target here if your SWD API provides a halt function.
     * Example: SWD_HaltTarget();
     */

    /* Step 4: Program and verify */
    LOG_INFO(LOG_MODULE_SWD,
             "Programming started (DESTRUCTIVE)");

    status = SWD_Program_Package(&g_target_package, &mismatches, &validation);

    LOG_INFO(LOG_MODULE_SWD, "Package validation: %s",
             Target_ValidationResultName(validation.result));
    LOG_INFO(LOG_MODULE_SWD,
             "Target IDCODE: 0x%08lX (Device ID: 0x%03lX), Flash: %lu KB",
             (unsigned long)validation.actual.dbg_idcode,
             (unsigned long)(validation.actual.dbg_idcode & 0x0FFFUL),
             (unsigned long)(validation.actual.flash_size_bytes / 1024UL));

    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD,
                  "Program image: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Program image: PASS");

    /* Step 5: Verification result */
    if (mismatches != 0U)
    {
        LOG_ERROR(LOG_MODULE_SWD,
                  "Verification: FAIL, mismatches = %d",
                  (unsigned long)mismatches);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD,
             "Verification: PASS (0 mismatches)");

    /* Step 6: Release and reset target */
    status = SWD_Program_RunTarget();

    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD,
                  "Target release/reset: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD,
             "Target release/reset: PASS");

    LOG_INFO(LOG_MODULE_SWD,
             "PROGRAM IMAGE TEST: ALL PASSED");
}