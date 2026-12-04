#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "swd_program.h"
#include "../../target/target_registry.h"
#include "../../target/cortex_m/cortex_m_core.h"
#include "storage/ram/storage_ram.h"
#include "crc/crc.h"

static void ReportProgress(SWD_Program_ProgressCb_t cb, void *ctx,
                           SWD_Program_Phase_t phase,
                           uint32_t done, uint32_t total)
{
    if (cb != NULL) cb(phase, done, total, ctx);
}

static void SetReport(SWD_Program_Report_t *report,
                      SWD_Program_Phase_t phase, uint32_t offset,
                      Storage_Status_t source_status, SWD_Status_t status)
{
    if (report != NULL)
    {
        report->phase = phase;
        report->image_offset_bytes = offset;
        report->source_status = source_status;
        report->status = status;
    }
}

static bool Target_IsValid(const Target_Flash_t *target, bool verify)
{
    const Target_FlashOps_t *ops;
    if ((target == NULL) || (target->ops == NULL) ||
        (target->flash_size == 0U) ||
        (target->program_unit_bytes == 0U) ||
        (target->program_alignment_bytes == 0U) ||
        ((target->program_unit_bytes % target->program_alignment_bytes) != 0U) ||
        ((target->flash_start % target->program_alignment_bytes) != 0U) ||
        (target->program_mode != TARGET_FLASH_PROGRAM_STANDARD) ||
        ((target->program_flags & ~(TARGET_FLASH_FLAG_REQUIRES_ERASED |
                                    TARGET_FLASH_FLAG_SUPPORTS_PARTIAL_WRITE)) != 0U)) return false;

    ops = target->ops;
    if ((ops->unlock == NULL) || (ops->lock == NULL) ||
        (ops->erase == NULL) || (verify && (ops->verify == NULL)))
        return false;

    switch ((Target_FlashProgramMode_t)target->program_mode)
    {
        case TARGET_FLASH_PROGRAM_STANDARD: return (ops->program != NULL);
        case TARGET_FLASH_PROGRAM_FAST:     return (ops->program_fast != NULL);
        case TARGET_FLASH_PROGRAM_BURST:    return (ops->program_burst != NULL);
        default:                            return false;
    }
}

static SWD_Status_t ProgramTargetChunk(const Target_Flash_t *target,
                                           uint32_t address,
                                           const uint8_t *data,
                                           uint32_t size_bytes)
{
    switch ((Target_FlashProgramMode_t)target->program_mode)
    {
        case TARGET_FLASH_PROGRAM_STANDARD:
            return target->ops->program(target->context, address, data, size_bytes);
        case TARGET_FLASH_PROGRAM_FAST:
            return target->ops->program_fast(target->context, address, data, size_bytes);
        case TARGET_FLASH_PROGRAM_BURST:
            return target->ops->program_burst(target->context, address, data, size_bytes);
        default:
            return SWD_STATUS_INVALID_PARAM;
    }
}

static SWD_Status_t ReadImageChunk(const Target_PackageReader_t *reader,
                                   uint32_t offset, uint8_t *buffer,
                                   uint32_t length, SWD_Program_Phase_t phase,
                                   SWD_Program_Report_t *report)
{
    Storage_Status_t source_status = STORAGE_STATUS_OK;
    Target_PackageReaderStatus_t result =
        Target_PackageReader_ReadImage(reader, offset, buffer, length,
                                       &source_status);
    if (result != TARGET_PACKAGE_READER_OK)
    {
        SetReport(report, phase, offset, source_status, SWD_STATUS_SOURCE_ERROR);
        return SWD_STATUS_SOURCE_ERROR;
    }
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Program_PackageReaderWithProgress(
    const Target_PackageReader_t *reader, uint32_t *workspace,
    uint32_t workspace_size_bytes, uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback, void *context,
    Target_ValidationReport_t *validation_report,
    SWD_Program_Report_t *program_report)
{
    Target_ValidationReport_t local_validation;
    Target_ValidationReport_t *validation =
        (validation_report != NULL) ? validation_report : &local_validation;
    const Target_PackageHeader_t *meta;
    const Target_Flash_t *target;
    const Target_FlashOps_t *ops;
    SWD_Status_t status, lock_status;
    CRC32_IEEE_Context_t crc;
    CRC32_IEEE_Context_t program_crc;
    uint32_t chunk_limit, chunk_bytes, offset, image_size, program_size;
    uint32_t valid_bytes, program_unit, total_mismatches = 0U;
    uint32_t first_mismatch_offset = UINT32_MAX;
    bool verify;

    if (mismatches != NULL) *mismatches = 0xFFFFFFFFUL;

    if ((reader == NULL) || (reader->storage == NULL) ||
        (mismatches == NULL) || (workspace == NULL) ||
        (workspace_size_bytes == 0U))
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_INVALID_ARGUMENT, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }
    meta = &reader->metadata;
    image_size = meta->image_size;

    target = Target_Registry_Find(meta->target_vendor_id, meta->target_family_id,
                                  meta->algorithm_id);
    if (target == NULL)
    {
        (void)memset(validation, 0, sizeof(*validation));
        validation->result = TARGET_VALIDATION_REGISTRY_MISMATCH;
        validation->swd_status = SWD_STATUS_INVALID_PARAM;
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_OK, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }

    status = Target_ValidatePackageMetadata(target, meta, validation);
    if (status != SWD_STATUS_OK)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_OK, status);
        return status;
    }

    verify = ((meta->package_flags & TARGET_PACKAGE_FLAG_VERIFY) != 0U);
    if (!Target_IsValid(target, verify))
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_OK, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }

    program_unit = target->program_unit_bytes;
    if ((program_unit == 0U) ||
        (image_size > (UINT32_MAX - (program_unit - 1U))) ||
        (((uintptr_t)workspace & 3U) != 0U) ||
        (workspace_size_bytes < program_unit))
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_INVALID_ARGUMENT, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((target->program_flags & TARGET_FLASH_FLAG_SUPPORTS_PARTIAL_WRITE) != 0U)
        program_size = image_size;
    else
        program_size = ((image_size + program_unit - 1U) / program_unit) * program_unit;
    if (program_size > target->flash_size)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_INVALID_ARGUMENT, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }
    chunk_limit = (workspace_size_bytes < program_size) ?
                  workspace_size_bytes : program_size;
    if ((target->max_program_bytes != 0U) &&
        (chunk_limit > target->max_program_bytes))
        chunk_limit = target->max_program_bytes;
    if (chunk_limit >= program_unit)
        chunk_limit -= chunk_limit % program_unit;
    else if (((target->program_flags & TARGET_FLASH_FLAG_SUPPORTS_PARTIAL_WRITE) == 0U) ||
             (program_size > workspace_size_bytes))
        chunk_limit = 0U;
    if (chunk_limit == 0U)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, 0U,
                  STORAGE_STATUS_INVALID_ARGUMENT, SWD_STATUS_INVALID_PARAM);
        return SWD_STATUS_INVALID_PARAM;
    }

    /* Full image CRC pre-scan: no target Flash unlock/erase before this ends. */
    CRC32_IEEE_Init(&crc);
    ReportProgress(callback, context, SWD_PROGRAM_PHASE_CRC_SCAN, 0U, image_size);
    for (offset = 0U; offset < image_size; )
    {
        chunk_bytes = image_size - offset;
        if (chunk_bytes > chunk_limit) chunk_bytes = chunk_limit;
        status = ReadImageChunk(reader, offset, (uint8_t *)workspace,
                                chunk_bytes, SWD_PROGRAM_PHASE_CRC_SCAN,
                                program_report);
        if (status != SWD_STATUS_OK) return status;

        CRC32_IEEE_Update(&crc, (const uint8_t *)workspace, chunk_bytes);
        offset += chunk_bytes;
        ReportProgress(callback, context, SWD_PROGRAM_PHASE_CRC_SCAN,
                       offset, image_size);
    }

    if (CRC32_IEEE_Final(&crc) != meta->image_crc32)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_CRC_SCAN, image_size,
                  STORAGE_STATUS_OK, SWD_STATUS_CRC_FAIL);
        return SWD_STATUS_CRC_FAIL;
    }

    status = CortexM_Halt();
    if (status != SWD_STATUS_OK)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                  STORAGE_STATUS_OK, status);
        return status;
    }

    ops = target->ops;
    {
        bool page_erase = ((meta->package_flags & TARGET_PACKAGE_FLAG_PAGE_ERASE) != 0U);
        Target_FlashEraseMode_t mode = page_erase ?
            TARGET_FLASH_ERASE_RANGE : TARGET_FLASH_ERASE_MASS;
        uint32_t erase_size = 0U;

        if (page_erase)
        {
            uint32_t erase_unit = target->erase_unit_bytes;
            uint32_t erase_units;
            if (erase_unit == 0U)
            {
                SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                          STORAGE_STATUS_OK, SWD_STATUS_INVALID_PARAM);
                return SWD_STATUS_INVALID_PARAM;
            }
            erase_units = program_size / erase_unit;
            if ((program_size % erase_unit) != 0U) erase_units++;
            if (erase_units > (UINT32_MAX / erase_unit))
            {
                SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                          STORAGE_STATUS_OK, SWD_STATUS_INVALID_PARAM);
                return SWD_STATUS_INVALID_PARAM;
            }
            erase_size = erase_units * erase_unit;
            if (erase_size > target->flash_size)
            {
                SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                          STORAGE_STATUS_OK, SWD_STATUS_INVALID_PARAM);
                return SWD_STATUS_INVALID_PARAM;
            }
        }

        status = ops->unlock(target->context);
        if (status != SWD_STATUS_OK)
        {
            SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                      STORAGE_STATUS_OK, status);
            return status;
        }

        ReportProgress(callback, context, SWD_PROGRAM_PHASE_ERASE, 0U, 1U);
        status = ops->erase(target->context, mode, target->flash_start, erase_size);
        if (status != SWD_STATUS_OK)
        {
            (void)ops->lock(target->context);
            SetReport(program_report, SWD_PROGRAM_PHASE_ERASE, 0U,
                      STORAGE_STATUS_OK, status);
            return status;
        }
        ReportProgress(callback, context, SWD_PROGRAM_PHASE_ERASE, 1U, 1U);
    }

    /*
     * Program the rounded target span. Source CRC covers only image_size;
     * bytes between image_size and program_size are synthesized as erased
     * Flash values (0xFF) in the caller's workspace.
     */
    CRC32_IEEE_Init(&program_crc);
    ReportProgress(callback, context, SWD_PROGRAM_PHASE_PROGRAM, 0U, program_size);
    for (offset = 0U; offset < program_size; )
    {
        chunk_bytes = program_size - offset;
        if (chunk_bytes > chunk_limit) chunk_bytes = chunk_limit;

        (void)memset(workspace, target->erase_value, chunk_bytes);
        valid_bytes = (offset < image_size) ? (image_size - offset) : 0U;
        if (valid_bytes > chunk_bytes) valid_bytes = chunk_bytes;

        if (valid_bytes != 0U)
        {
            status = ReadImageChunk(reader, offset, (uint8_t *)workspace,
                                    valid_bytes, SWD_PROGRAM_PHASE_PROGRAM,
                                    program_report);
            if (status != SWD_STATUS_OK)
            {
                (void)ops->lock(target->context);
                return status;
            }

            CRC32_IEEE_Update(&program_crc, (const uint8_t *)workspace,
                              valid_bytes);
        }

        status = ProgramTargetChunk(target, target->flash_start + offset,
                                    (const uint8_t *)workspace, chunk_bytes);
        if (status != SWD_STATUS_OK)
        {
            (void)ops->lock(target->context);
            SetReport(program_report, SWD_PROGRAM_PHASE_PROGRAM, offset,
                      STORAGE_STATUS_OK, status);
            return status;
        }

        offset += chunk_bytes;
        ReportProgress(callback, context, SWD_PROGRAM_PHASE_PROGRAM,
                       offset, program_size);
    }

    if (CRC32_IEEE_Final(&program_crc) != meta->image_crc32)
    {
        (void)ops->lock(target->context);
        SetReport(program_report, SWD_PROGRAM_PHASE_PROGRAM, image_size,
                  STORAGE_STATUS_OK, SWD_STATUS_CRC_FAIL);
        return SWD_STATUS_CRC_FAIL;
    }

    lock_status = ops->lock(target->context);
    if (lock_status != SWD_STATUS_OK)
    {
        SetReport(program_report, SWD_PROGRAM_PHASE_PROGRAM, image_size,
                  STORAGE_STATUS_OK, lock_status);
        return lock_status;
    }

    if (!verify)
    {
        *mismatches = 0xFFFFFFFFUL;
        SetReport(program_report, SWD_PROGRAM_PHASE_PROGRAM, image_size,
                  STORAGE_STATUS_OK, SWD_STATUS_OK);
        return SWD_STATUS_OK;
    }

    ReportProgress(callback, context, SWD_PROGRAM_PHASE_VERIFY, 0U, program_size);
    for (offset = 0U; offset < program_size; )
    {
        uint32_t chunk_mismatches = 0U;
        chunk_bytes = program_size - offset;
        if (chunk_bytes > chunk_limit) chunk_bytes = chunk_limit;

        (void)memset(workspace, target->erase_value, chunk_bytes);
        valid_bytes = (offset < image_size) ? (image_size - offset) : 0U;
        if (valid_bytes > chunk_bytes) valid_bytes = chunk_bytes;

        if (valid_bytes != 0U)
        {
            status = ReadImageChunk(reader, offset, (uint8_t *)workspace,
                                    valid_bytes, SWD_PROGRAM_PHASE_VERIFY,
                                    program_report);
            if (status != SWD_STATUS_OK) return status;
        }

        status = ops->verify(target->context, target->flash_start + offset,
                             (const uint8_t *)workspace, chunk_bytes,
                             &chunk_mismatches);
        if (status != SWD_STATUS_OK)
        {
            SetReport(program_report, SWD_PROGRAM_PHASE_VERIFY, offset,
                      STORAGE_STATUS_OK, status);
            return status;
        }

        total_mismatches += chunk_mismatches;
        if ((chunk_mismatches != 0U) && (first_mismatch_offset == UINT32_MAX))
            first_mismatch_offset = offset;

        offset += chunk_bytes;
        ReportProgress(callback, context, SWD_PROGRAM_PHASE_VERIFY,
                       offset, program_size);
    }

    *mismatches = total_mismatches;
    status = (total_mismatches == 0U) ? SWD_STATUS_OK : SWD_STATUS_VERIFY_FAIL;
    SetReport(program_report, SWD_PROGRAM_PHASE_VERIFY,
              (first_mismatch_offset != UINT32_MAX) ?
                  first_mismatch_offset : image_size,
              STORAGE_STATUS_OK, status);
    return status;
}

SWD_Status_t SWD_Program_PackageReader(
    const Target_PackageReader_t *reader, uint32_t *workspace,
    uint32_t workspace_size_bytes, uint32_t *mismatches,
    Target_ValidationReport_t *validation_report,
    SWD_Program_Report_t *program_report)
{
    return SWD_Program_PackageReaderWithProgress(
        reader, workspace, workspace_size_bytes, mismatches,
        NULL, NULL, validation_report, program_report);
}

/* Legacy RAM API: adapt the resident image to Storage_t and use the same engine. */
SWD_Status_t SWD_Program_PackageWithProgress(
    const Target_ImagePackage_t *package, uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback, void *context,
    Target_ValidationReport_t *validation_report)
{
    Storage_t storage;
    Storage_RamContext_t ram_context;
    Target_PackageReader_t reader;
    uint32_t workspace[SWD_PROGRAM_DEFAULT_WORKSPACE_BYTES / sizeof(uint32_t)];
    SWD_Program_Report_t program_report;

    if ((package == NULL) || (package->image == NULL))
    {
        if (mismatches != NULL) *mismatches = 0xFFFFFFFFUL;
        return SWD_STATUS_INVALID_PARAM;
    }

    if (Storage_Ram_Init(&storage, &ram_context, package->image,
                         package->metadata.image_size) != STORAGE_STATUS_OK)
        return SWD_STATUS_INVALID_PARAM;

    (void)memset(&reader, 0, sizeof(reader));
    reader.storage = &storage;
    reader.metadata = package->metadata;
    reader.image_storage_offset = 0U;

    return SWD_Program_PackageReaderWithProgress(
        &reader, workspace, sizeof(workspace), mismatches,
        callback, context, validation_report, &program_report);
}

SWD_Status_t SWD_Program_Package(const Target_ImagePackage_t *package,
                                 uint32_t *mismatches,
                                 Target_ValidationReport_t *validation_report)
{
    return SWD_Program_PackageWithProgress(package, mismatches, NULL, NULL,
                                           validation_report);
}

SWD_Status_t SWD_Program_RunTarget(void)
{
    return CortexM_ResetAndRun();
}
