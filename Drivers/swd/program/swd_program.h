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

/* --------------------------------------------------------------------------
 * Progress reporting
 * -------------------------------------------------------------------------- */

typedef enum
{
    SWD_PROGRAM_PHASE_ERASE = 0,
    SWD_PROGRAM_PHASE_PROGRAM,
    SWD_PROGRAM_PHASE_VERIFY
} SWD_Program_Phase_t;

typedef void (*SWD_Program_ProgressCb_t)(SWD_Program_Phase_t phase,
                                         uint32_t done, uint32_t total,
                                         void *context);

/**
 * @brief Program an image at the start of the selected target's Flash.
 *
 * Sequence: unlock, erase_all, program, lock, verify.
 * The Flash is locked again after programming, including on an error path.
 *
 * @param target      selected target descriptor (geometry + operation table)
 * @param image       image as little-endian 32-bit words
 * @param words       non-zero, even number of words
 * @param mismatches  receives the number of mismatched words after verification
 *
 * *mismatches is initialized to 0xFFFFFFFF ("not verified"). A non-zero
 * verification mismatch returns SWD_STATUS_VERIFY_FAIL. The optional report
 * receives the exact package/target validation result and runtime identifiers.
 */
SWD_Status_t SWD_Program_Package(const Target_Flash_t *target,
                                const Target_ImagePackage_t *package,
                                uint32_t *mismatches,
                                Target_ValidationReport_t *validation_report);

SWD_Status_t SWD_Program_PackageWithProgress(
    const Target_Flash_t *target,
    const Target_ImagePackage_t *package,
    uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback,
    void *context,
    Target_ValidationReport_t *validation_report);

SWD_Status_t SWD_Program_Image(const Target_Flash_t *target,
                               const uint32_t *image, uint32_t words,
                               uint32_t *mismatches);

SWD_Status_t SWD_Program_ImageWithProgress(const Target_Flash_t *target,
                                           const uint32_t *image, uint32_t words,
                                           uint32_t *mismatches,
                                           SWD_Program_ProgressCb_t callback,
                                           void *context);

/**
 * @brief Release the halted Cortex-M core and request a system reset.
 */
SWD_Status_t SWD_Program_RunTarget(void);

#endif /* SWD_PROGRAM_H */
