#include <stdint.h>
#include <stdbool.h>

#include "../program/swd_program.h"
#include "../swd.h"
#include "../mem/swd_mem.h"
#include "target_image.h"

#include "logger/frontend/logger.h"
#include "progress/progress.h"
#include "progress/progress_serial.h"


static bool s_program_test_done = false;

/* Keep phase indices aligned with SWD_Program_Phase_t. */
static const Progress_Stage_t s_program_stages[] =
{
    { "CRC",     10U },
    { "ERASE",    1U },
    { "PROGRAM", 75U },
    { "VERIFY",  14U }
};

static void OnProgramProgress(SWD_Program_Phase_t phase,
                              uint32_t done,
                              uint32_t total,
                              void *context)
{
    uint8_t stage_index;

    (void)context;
    /* Display order is CRC -> erase -> program -> verify, while preserving
     * the numeric values of the legacy public phase enum. */
    switch (phase)
    {
        case SWD_PROGRAM_PHASE_CRC_SCAN: stage_index = 0U; break;
        case SWD_PROGRAM_PHASE_ERASE:    stage_index = 1U; break;
        case SWD_PROGRAM_PHASE_PROGRAM:  stage_index = 2U; break;
        case SWD_PROGRAM_PHASE_VERIFY:   stage_index = 3U; break;
        default: return;
    }
    Progress_Update(stage_index, done, total);
}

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

    /* Step 1: Validate image. */
    if ((g_target_package.metadata.image_size == 0U) ||
        ((g_target_package.metadata.image_size & 7U) != 0U))
    {
        LOG_ERROR(LOG_MODULE_SWD, "Invalid image size");
        return;
    }

    LOG_INFO(LOG_MODULE_SWD,
             "Image size: %lu bytes (%lu words)",
             (unsigned long)g_target_package.metadata.image_size,
             (unsigned long)(g_target_package.metadata.image_size / 4U));

    /* Step 2: Initialise the SWD physical layer. */
    status = SWD_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "SWD init: FAIL (%d)", status);
        return;
    }

    /* Step 3: Enter SWD mode and read DPIDR as the first DP transaction. */
    status = SWD_Connect();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target connect: FAIL (%d)", status);
        return;
    }

    uint32_t dp_idcode = 0U;
    status = SWD_ReadDPIDCODE(&dp_idcode);
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target DPIDR read: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target connect: PASS, DPIDR = 0x%08lX",
             (unsigned long)dp_idcode);

    /* Step 4: Request and confirm Debug/System power-up. */
    status = SWD_RequestDebugSystemPower();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target power-up: FAIL (%d)", status);
        return;
    }

    /* Step 5: Configure MEM-AP before any target memory access. */
    status = SWD_Mem_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "MEM-AP init: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target debug access: READY");

    /* Step 6: Program and verify with shared progress reporting. */
    LOG_INFO(LOG_MODULE_SWD, "Programming started (DESTRUCTIVE)");

    Progress_Start(s_program_stages,
                   (uint8_t)(sizeof(s_program_stages) / sizeof(s_program_stages[0])),
                   ProgressSink_Serial,
                   NULL);

    status = SWD_Program_PackageWithProgress(&g_target_package,
                                             &mismatches,
                                             OnProgramProgress,
                                             NULL,
                                             &validation);

    LOG_INFO(LOG_MODULE_SWD, "Package validation: %s",
             Target_ValidationResultName(validation.result));
    LOG_INFO(LOG_MODULE_SWD,
             "Target IDCODE: 0x%08lX (Device ID: 0x%03lX), Flash: %lu KB",
             (unsigned long)validation.actual.dbg_idcode,
             (unsigned long)(validation.actual.dbg_idcode & 0x0FFFUL),
             (unsigned long)(validation.actual.flash_size_bytes / 1024UL));

    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Program image: FAIL (%d)", status);
        return;
    }

    Progress_Finish();

    LOG_INFO(LOG_MODULE_SWD, "Program image: PASS");

    /* Step 7: Report verification only when the package requested it. */
    if ((g_target_package.metadata.package_flags & TARGET_PACKAGE_FLAG_VERIFY) != 0U)
    {
        if (mismatches != 0U)
        {
            LOG_ERROR(LOG_MODULE_SWD,
                      "Verification: FAIL, mismatches = %d",
                      (unsigned long)mismatches);
            return;
        }

        LOG_INFO(LOG_MODULE_SWD, "Verification: PASS (0 mismatches)");
    }
    else
    {
        /* 0xFFFFFFFF is the Program Engine's documented "not verified" value. */
        if (mismatches != 0xFFFFFFFFUL)
        {
            LOG_ERROR(LOG_MODULE_SWD,
                      "Verification state invalid: mismatches = 0x%08lX",
                      (unsigned long)mismatches);
            return;
        }

        LOG_INFO(LOG_MODULE_SWD, "Verification: SKIPPED (package flag disabled)");
    }

    /* Step 8: Release and reset target. */
    status = SWD_Program_RunTarget();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target release/reset: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target release/reset: PASS");
    LOG_INFO(LOG_MODULE_SWD, "PROGRAM IMAGE TEST: ALL PASSED");
}
