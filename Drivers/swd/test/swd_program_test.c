#include <stdint.h>
#include <string.h>
#include <stdbool.h>

#include "../program/swd_program.h"
#include "../swd.h"
#include "../mem/swd_mem.h"
#include "storage/ram/storage_ram.h"
#include "target_image.h"
#include "../../target/stm32/stm32f4/stm32f4_target.h"

#include "logger/frontend/logger.h"
#include "progress/progress.h"
#include "progress/progress_serial.h"


static bool s_program_test_done = false;

/*
 * The built-in image resides in internal MCU Flash (const target_image.c).
 * Keep the streaming workspace static: never reserve 1 KB on the call stack.
 */
static Storage_t s_image_storage;
static Storage_RamContext_t s_image_storage_context;
static Target_PackageReader_t s_image_reader;
static uint32_t s_program_workspace[
    SWD_PROGRAM_DEFAULT_WORKSPACE_BYTES / sizeof(uint32_t)
];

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
    Storage_Status_t storage_status;

    if (s_program_test_done)
    {
        return;
    }

    s_program_test_done = true;

    LOG_INFO(LOG_MODULE_SWD, "================================");
    LOG_INFO(LOG_MODULE_SWD, "PROGRAM IMAGE TEST: START");
    LOG_INFO(LOG_MODULE_SWD, "================================");

    /* Step 1: Validate image. */
    if (g_target_package.metadata.image_size == 0U)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Invalid image size");
        return;
    }

    LOG_INFO(LOG_MODULE_SWD,
             "Image size: %lu bytes (%lu words)",
             (unsigned long)g_target_package.metadata.image_size,
             (unsigned long)((g_target_package.metadata.image_size + 3U) / 4U));

    /*
     * Step 2: Expose the const image as a read-only byte source.
     * Storage_Ram_Init does not copy the image; reads are served directly
     * from g_target_image in MCU Flash. The package metadata is retained.
     */
    storage_status = Storage_Ram_Init(&s_image_storage,
                                      &s_image_storage_context,
                                      g_target_image,
                                      g_target_package.metadata.image_size);
    if (storage_status != STORAGE_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Image source init: FAIL (%d)", storage_status);
        return;
    }

    (void)memset(&s_image_reader, 0, sizeof(s_image_reader));
    s_image_reader.storage = &s_image_storage;
    s_image_reader.metadata = g_target_package.metadata;
    s_image_reader.image_storage_offset = 0U;

    /* Step 3: Initialise the SWD physical layer. */
    status = SWD_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "SWD init: FAIL (%d)", status);
        return;
    }

    /* Step 4: Enter SWD mode and read DPIDR as the first DP transaction. */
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

    /* Step 5: Request and confirm Debug/System power-up. */
    status = SWD_RequestDebugSystemPower();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target power-up: FAIL (%d)", status);
        return;
    }

    /* Step 6: Configure MEM-AP before any target memory access. */
    status = SWD_Mem_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "MEM-AP init: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target debug access: READY");

    /* Step 7: Stream, program and verify with shared progress reporting. */
    LOG_INFO(LOG_MODULE_SWD, "Programming started (DESTRUCTIVE)");

    Progress_Start(s_program_stages,
                   (uint8_t)(sizeof(s_program_stages) / sizeof(s_program_stages[0])),
                   ProgressSink_Serial,
                   NULL);

    status = SWD_Program_PackageReaderWithProgress(
        &s_image_reader,
        s_program_workspace,
        sizeof(s_program_workspace),
        &mismatches,
        OnProgramProgress,
        NULL,
        &validation,
        NULL);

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

    /* Step 8: Report verification only when the package requested it. */
    if ((g_target_package.metadata.package_flags & TARGET_PACKAGE_FLAG_VERIFY) != 0U)
    {
        if (mismatches != 0U)
        {
            LOG_ERROR(LOG_MODULE_SWD,
                      "Verification: FAIL, mismatches = %lu",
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

    /* Step 9: Release and reset target. */
    status = SWD_Program_RunTarget();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "Target release/reset: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "Target release/reset: PASS");
    LOG_INFO(LOG_MODULE_SWD, "PROGRAM IMAGE TEST: ALL PASSED");
}


/*
 * DESTRUCTIVE F4 test: programs the dedicated STM32F401RCT6 test package.
 * After successful programming and verification, reset and run the target
 * so the dedicated PC13 blink firmware starts executing.
 */
void SWD_FlashTestImageF4(void)
{
    static uint32_t s_runs = 0U;
    SWD_Status_t status;
    uint32_t mismatches = 0xFFFFFFFFUL;
    Target_ValidationReport_t validation;
    Storage_Status_t storage_status;

    if (s_runs >= 5U)
    {
        return;
    }
    s_runs++;

    LOG_INFO(LOG_MODULE_SWD,
             "STM32F401RCT6 PACKAGE: program %lu bytes, DESTRUCTIVE",
             (unsigned long)g_target_package_f4.metadata.image_size);
    LOG_INFO(LOG_MODULE_SWD,
             "F4 test payload is a dedicated F401 image; target will run after verification");

    storage_status = Storage_Ram_Init(&s_image_storage,
                                      &s_image_storage_context,
                                      g_target_package_f4.image,
                                      g_target_package_f4.metadata.image_size);
    if (storage_status != STORAGE_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 image source init: FAIL (%d)", storage_status);
        return;
    }

    (void)memset(&s_image_reader, 0, sizeof(s_image_reader));
    s_image_reader.storage = &s_image_storage;
    s_image_reader.metadata = g_target_package_f4.metadata;
    s_image_reader.image_storage_offset = 0U;

    status = SWD_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 SWD init: FAIL (%d)", status);
        return;
    }

    status = SWD_Connect();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 target connect: FAIL (%d)", status);
        return;
    }

    uint32_t dp_idcode = 0U;
    status = SWD_ReadDPIDCODE(&dp_idcode);
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 DPIDR read: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "F4 target connect: PASS, DPIDR = 0x%08lX",
             (unsigned long)dp_idcode);

    status = SWD_RequestDebugSystemPower();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 target power-up: FAIL (%d)", status);
        return;
    }

    status = SWD_Mem_Init();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 MEM-AP init: FAIL (%d)", status);
        return;
    }

    Progress_Start(s_program_stages,
                   (uint8_t)(sizeof(s_program_stages) / sizeof(s_program_stages[0])),
                   ProgressSink_Serial,
                   NULL);

    status = SWD_Program_PackageReaderWithProgress(
        &s_image_reader,
        s_program_workspace,
        sizeof(s_program_workspace),
        &mismatches,
        OnProgramProgress,
        NULL,
        &validation,
        NULL);

    /*
     * Keep identity fields on separate lines. The logger has a bounded line
     * buffer; the previous combined line was truncated before the IDCODE
     * and Flash-size fields could be read reliably from the serial log.
     */
    LOG_INFO(LOG_MODULE_SWD, "F4 validation: %s, SWD=%d",
             Target_ValidationResultName(validation.result),
             (int)validation.swd_status);
    LOG_INFO(LOG_MODULE_SWD, "F4 DPIDR=0x%08lX, CPUID=0x%08lX",
             (unsigned long)validation.actual.dp_idcode,
             (unsigned long)validation.actual.cpuid);
    LOG_INFO(LOG_MODULE_SWD,
             "F4 DBGMCU_IDCODE=0x%08lX, Device ID=0x%03lX, Revision=0x%04lX",
             (unsigned long)validation.actual.dbg_idcode,
             (unsigned long)validation.actual.device_id,
             (unsigned long)validation.actual.revision_id);
    LOG_INFO(LOG_MODULE_SWD, "F4 Flash size: %lu bytes (%lu KB)",
             (unsigned long)validation.actual.flash_size_bytes,
             (unsigned long)(validation.actual.flash_size_bytes / 1024UL));

    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 package program: FAIL (%d)", status);
        return;
    }

    Progress_Finish();

    LOG_INFO(LOG_MODULE_SWD, "F4 package program: PASS, mismatches = %lu",
             (unsigned long)mismatches);

    if (mismatches != 0U)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 package verification: FAIL");
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "F4 package verification: PASS");

    /* Start the newly programmed F401 image only after verification passes. */
    status = SWD_Program_RunTarget();
    if (status != SWD_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SWD, "F4 target release/reset: FAIL (%d)", status);
        return;
    }

    LOG_INFO(LOG_MODULE_SWD, "F4 target release/reset: PASS");
    LOG_INFO(LOG_MODULE_SWD, "F4 test: ALL PASSED");
}
