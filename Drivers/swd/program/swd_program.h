#ifndef SWD_PROGRAM_H
#define SWD_PROGRAM_H

/**
 * @file    swd_program.h
 * @brief   Generic image programming over SWD using a selected target descriptor.
 *
 * The Program Engine knows only Target_Flash_t. MCU-specific register access,
 * erase/program algorithms and Flash geometry belong to the target driver.
 *
 * Preconditions:
 *   1. SWD connection and debug/system power-up are complete.
 *   2. SWD_Mem_Init() has been called.
 *   3. The Program Engine halts the target core before programming.
 */

#include <stdint.h>
#include "../swd_types.h"
#include "../../target/target_flash.h"
#include "../../target/package/target_package.h"
#include "../../target/target_validation.h"
#include "../../target/package/target_package_reader.h"
#include "../../storage/storage.h"


/* Default caller workspace size for streaming programming (bytes). */
#define SWD_PROGRAM_DEFAULT_WORKSPACE_BYTES (1024U)

/* Keep legacy phase values stable; CRC_SCAN is appended as a new phase. */
typedef enum
{
    SWD_PROGRAM_PHASE_ERASE = 0,
    SWD_PROGRAM_PHASE_PROGRAM = 1,
    SWD_PROGRAM_PHASE_VERIFY = 2,
    SWD_PROGRAM_PHASE_CRC_SCAN = 3
} SWD_Program_Phase_t;

typedef void (*SWD_Program_ProgressCb_t)(SWD_Program_Phase_t phase,
                                         uint32_t done, uint32_t total,
                                         void *context);

typedef struct
{
    SWD_Program_Phase_t phase;
    uint32_t image_offset_bytes;
    Storage_Status_t source_status;
    SWD_Status_t status;
} SWD_Program_Report_t;

/* The caller supplies an aligned workspace whose size is a multiple of the
 * selected target's program unit. Full image CRC is checked before erase. */
SWD_Status_t SWD_Program_PackageReaderWithProgress(
    const Target_PackageReader_t *reader,
    uint32_t *workspace,
    uint32_t workspace_size_bytes,
    uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback,
    void *context,
    Target_ValidationReport_t *validation_report,
    SWD_Program_Report_t *program_report
);

/* Backward-compatible RAM-resident package API. */
SWD_Status_t SWD_Program_Package(const Target_ImagePackage_t *package,
                                 uint32_t *mismatches,
                                 Target_ValidationReport_t *validation_report);

SWD_Status_t SWD_Program_PackageWithProgress(
    const Target_ImagePackage_t *package,
    uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback,
    void *context,
    Target_ValidationReport_t *validation_report
);

SWD_Status_t SWD_Program_PackageReader(
    const Target_PackageReader_t *reader,
    uint32_t *workspace,
    uint32_t workspace_size_bytes,
    uint32_t *mismatches,
    Target_ValidationReport_t *validation_report,
    SWD_Program_Report_t *program_report
);

/**
 * @brief Release the halted Cortex-M core and request a system reset.
 */
SWD_Status_t SWD_Program_RunTarget(void);

#endif /* SWD_PROGRAM_H */
