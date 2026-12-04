/**
 * Generic, non-destructive package and target validation.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "target_validation.h"
#include "crc/crc.h"

const char *Target_ValidationResultName(Target_ValidationResult_t result)
{
    switch (result)
    {
        case TARGET_VALIDATION_PASS: return "PASS";
        case TARGET_VALIDATION_INVALID_ARGUMENT: return "INVALID_ARGUMENT";
        case TARGET_VALIDATION_BAD_PACKAGE: return "BAD_PACKAGE";
        case TARGET_VALIDATION_BAD_PACKAGE_CRC: return "BAD_PACKAGE_CRC";
        case TARGET_VALIDATION_PROTOCOL_MISMATCH: return "PROTOCOL_MISMATCH";
        case TARGET_VALIDATION_REGISTRY_MISMATCH: return "REGISTRY_MISMATCH";
        case TARGET_VALIDATION_DPIDR_MISMATCH: return "DPIDR_MISMATCH";
        case TARGET_VALIDATION_CPUID_MISMATCH: return "CPUID_MISMATCH";
        case TARGET_VALIDATION_DEVICE_ID_MISMATCH: return "DEVICE_ID_MISMATCH";
        case TARGET_VALIDATION_REVISION_MISMATCH: return "REVISION_MISMATCH";
        case TARGET_VALIDATION_FLASH_SIZE_MISMATCH: return "FLASH_SIZE_MISMATCH";
        case TARGET_VALIDATION_MEMORY_MAP_MISMATCH: return "MEMORY_MAP_MISMATCH";
        case TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH: return "FLASH_GEOMETRY_MISMATCH";
        case TARGET_VALIDATION_CAPABILITY_MISMATCH: return "CAPABILITY_MISMATCH";
        case TARGET_VALIDATION_IDENTITY_READ_ERROR: return "IDENTITY_READ_ERROR";
        default: return "UNKNOWN";
    }
}

static SWD_Status_t Validation_Fail(Target_ValidationReport_t *report,
                                    Target_ValidationResult_t result)
{
    if (report != NULL)
    {
        report->result = result;
        report->swd_status = SWD_STATUS_INVALID_PARAM;
    }
    return SWD_STATUS_INVALID_PARAM;
}

SWD_Status_t Target_ValidatePackageMetadata(const Target_Flash_t *target,
                                            const Target_PackageHeader_t *meta,
                                            Target_ValidationReport_t *report)
{
    Target_PackageHeader_t header_copy;
    Target_RuntimeInfo_t actual = {0U};
    SWD_Status_t status;
    uint32_t expected_package_size;
    uint32_t padded_program_size;
    uint32_t reserved_index;

    if (report != NULL)
    {
        report->result = TARGET_VALIDATION_INVALID_ARGUMENT;
        report->swd_status = SWD_STATUS_INVALID_PARAM;
        report->actual = actual;
    }

    if ((target == NULL) || (meta == NULL) ||
        (target->ops == NULL) || (target->ops->read_identity == NULL))
        return Validation_Fail(report, TARGET_VALIDATION_INVALID_ARGUMENT);

    if ((meta->magic != TARGET_PACKAGE_MAGIC) ||
        (meta->format_version != TARGET_PACKAGE_FORMAT_VERSION) ||
        (meta->header_size != TARGET_PACKAGE_HEADER_SIZE) ||
        (meta->protocol_id != TARGET_PACKAGE_PROTOCOL_SWD) ||
        (meta->image_size == 0U) ||
        (meta->image_offset != meta->header_size) ||
        (meta->image_size > (UINT32_MAX - meta->image_offset)))
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);

    expected_package_size = meta->image_offset + meta->image_size;
    if ((meta->package_size != expected_package_size) ||
        (meta->program_unit_bytes == 0U) ||
        (memchr(meta->firmware_name, '\0', sizeof(meta->firmware_name)) == NULL) ||
        (memchr(meta->target_name, '\0', sizeof(meta->target_name)) == NULL))
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);

    /* Validate physical programming contract; FAST/BURST are not implemented. */
    if ((target->program_unit_bytes == 0U) ||
        (target->program_alignment_bytes == 0U) ||
        (meta->program_unit_bytes != target->program_unit_bytes) ||
        ((target->program_mode != TARGET_FLASH_PROGRAM_STANDARD) &&
         (target->program_mode != TARGET_FLASH_PROGRAM_FAST) &&
         (target->program_mode != TARGET_FLASH_PROGRAM_BURST)) ||
        ((target->program_mode == TARGET_FLASH_PROGRAM_STANDARD) &&
         (target->ops->program == NULL)) ||
        ((target->program_mode == TARGET_FLASH_PROGRAM_FAST) &&
         (target->ops->program_fast == NULL)) ||
        ((target->program_mode == TARGET_FLASH_PROGRAM_BURST) &&
         (target->ops->program_burst == NULL)) ||
        ((target->program_flags & ~(TARGET_FLASH_FLAG_REQUIRES_ERASED |
                                    TARGET_FLASH_FLAG_SUPPORTS_PARTIAL_WRITE)) != 0U) ||
        (meta->image_size > (UINT32_MAX - (uint32_t)(target->program_unit_bytes - 1U))))
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);

    /* Keep source image size/CRC unchanged; only physical span may be rounded. */
    if ((target->program_flags & TARGET_FLASH_FLAG_SUPPORTS_PARTIAL_WRITE) != 0U)
        padded_program_size = meta->image_size;
    else
        padded_program_size =
            ((meta->image_size + (uint32_t)target->program_unit_bytes - 1U) /
             (uint32_t)target->program_unit_bytes) * (uint32_t)target->program_unit_bytes;
    if ((padded_program_size > meta->flash_size_bytes) ||
        ((target->flash_start % target->program_alignment_bytes) != 0U) ||
        ((meta->flash_start_address % target->program_alignment_bytes) != 0U) ||
        ((meta->program_unit_bytes % target->program_alignment_bytes) != 0U))
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);

    /* Header metadata controls target selection and destructive Flash actions. */
    if (meta->header_crc32 == 0U)
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE_CRC);
    memcpy(&header_copy, meta, sizeof(header_copy));
    header_copy.header_crc32 = 0U;
    if (CRC32_IEEE((const uint8_t *)&header_copy,
                         (uint32_t)sizeof(header_copy)) != meta->header_crc32)
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE_CRC);

    for (reserved_index = 0U; reserved_index < sizeof(meta->reserved); reserved_index++)
    {
        if (meta->reserved[reserved_index] != 0U)
            return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);
    }

    if ((meta->target_vendor_id != target->vendor_id) ||
        (meta->target_family_id != target->family_id) ||
        (meta->algorithm_id != target->algorithm_id))
        return Validation_Fail(report, TARGET_VALIDATION_REGISTRY_MISMATCH);

    if ((meta->flash_start_address != target->flash_start) ||
        (meta->flash_size_bytes > target->flash_size) ||
        (meta->sram_start_address != target->sram_start) ||
        (meta->sram_size_bytes == 0U) ||
        (meta->sram_size_bytes > target->sram_size))
        return Validation_Fail(report, TARGET_VALIDATION_MEMORY_MAP_MISMATCH);

    if ((meta->erase_unit_bytes != target->erase_unit_bytes) ||
        (meta->program_unit_bytes != target->program_unit_bytes))
        return Validation_Fail(report, TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH);

    if ((meta->required_capabilities & ~target->capabilities) != 0U)
        return Validation_Fail(report, TARGET_VALIDATION_CAPABILITY_MISMATCH);

    {
        const uint16_t mass_erase =
            meta->package_flags & TARGET_PACKAGE_FLAG_MASS_ERASE;
        const uint16_t page_erase =
            meta->package_flags & TARGET_PACKAGE_FLAG_PAGE_ERASE;

        if (((target->program_flags & TARGET_FLASH_FLAG_REQUIRES_ERASED) != 0U) &&
            (mass_erase == 0U) && (page_erase == 0U))
            return Validation_Fail(report, TARGET_VALIDATION_CAPABILITY_MISMATCH);

        if (((meta->package_flags & ~(TARGET_PACKAGE_FLAG_VERIFY |
                                      TARGET_PACKAGE_FLAG_MASS_ERASE |
                                      TARGET_PACKAGE_FLAG_PAGE_ERASE |
                                      TARGET_PACKAGE_FLAG_RAW_BINARY)) != 0U) ||
            ((mass_erase != 0U) && (page_erase != 0U)) ||
            (((meta->package_flags & TARGET_PACKAGE_FLAG_VERIFY) != 0U) &&
             ((target->capabilities & TARGET_CAP_VERIFY) == 0U)) ||
            ((page_erase != 0U) ?
             ((target->capabilities & TARGET_CAP_PAGE_ERASE) == 0U) :
             ((target->capabilities & TARGET_CAP_MASS_ERASE) == 0U)))
        {
            return Validation_Fail(report, TARGET_VALIDATION_CAPABILITY_MISMATCH);
        }

        if ((page_erase != 0U) &&
            ((meta->erase_unit_bytes == 0U) ||
             ((target->flash_start % meta->erase_unit_bytes) != 0U)))
        {
            return Validation_Fail(report, TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH);
        }

        if (page_erase != 0U)
        {
            uint32_t erase_units;

            if (meta->erase_unit_bytes == 0U)
                return Validation_Fail(report, TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH);

            erase_units = padded_program_size / meta->erase_unit_bytes;
            if ((padded_program_size % meta->erase_unit_bytes) != 0U)
                erase_units++;

            if ((erase_units > (UINT32_MAX / meta->erase_unit_bytes)) ||
                ((erase_units * meta->erase_unit_bytes) > meta->flash_size_bytes))
                return Validation_Fail(report, TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH);
        }
    }

    /* Runtime reads happen only after package-only checks have passed. */
    status = target->ops->read_identity(target->context, &actual);
    if (report != NULL)
    {
        report->actual = actual;
        report->swd_status = status;
    }
    if (status != SWD_STATUS_OK)
    {
        if (report != NULL) report->result = TARGET_VALIDATION_IDENTITY_READ_ERROR;
        return status;
    }

    /* Optional legacy/general-purpose target ID field. */
    switch (meta->target_id_kind)
    {
        case TARGET_PACKAGE_ID_NONE:
            if ((meta->target_id_value != 0U) || (meta->target_id_mask != 0U))
                return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);
            break;

        case TARGET_PACKAGE_ID_DPIDR:
            if ((meta->target_id_mask == 0U) ||
                ((actual.dp_idcode & meta->target_id_mask) !=
                 (meta->target_id_value & meta->target_id_mask)))
            {
                if (report != NULL) report->result = TARGET_VALIDATION_DPIDR_MISMATCH;
                return SWD_STATUS_INVALID_PARAM;
            }
            break;

        case TARGET_PACKAGE_ID_DBGMCU_IDCODE:
            if ((meta->target_id_mask == 0U) ||
                ((actual.dbg_idcode & meta->target_id_mask) !=
                 (meta->target_id_value & meta->target_id_mask)))
            {
                if (report != NULL) report->result = TARGET_VALIDATION_DEVICE_ID_MISMATCH;
                return SWD_STATUS_INVALID_PARAM;
            }
            break;

        default:
            return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE);
    }

    if ((meta->dp_idcode_mask != 0U) &&
        ((actual.dp_idcode & meta->dp_idcode_mask) !=
         (meta->dp_idcode & meta->dp_idcode_mask)))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_DPIDR_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((meta->cpuid_mask != 0U) &&
        ((actual.cpuid & meta->cpuid_mask) != (meta->cpuid & meta->cpuid_mask)))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_CPUID_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((meta->device_id_mask != 0U) &&
        ((actual.device_id & meta->device_id_mask) !=
         ((uint32_t)meta->device_id & meta->device_id_mask)))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_DEVICE_ID_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((meta->revision_id_mask != 0U) &&
        ((actual.revision_id & meta->revision_id_mask) !=
         ((uint32_t)meta->revision_id & meta->revision_id_mask)))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_REVISION_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((actual.sram_start_address != meta->sram_start_address) ||
        (actual.sram_size_bytes != meta->sram_size_bytes))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_MEMORY_MAP_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if ((actual.flash_size_bytes != meta->flash_size_bytes) ||
        (actual.flash_size_bytes > target->flash_size))
    {
        if (report != NULL) report->result = TARGET_VALIDATION_FLASH_SIZE_MISMATCH;
        return SWD_STATUS_INVALID_PARAM;
    }

    if (report != NULL)
    {
        report->result = TARGET_VALIDATION_PASS;
        report->swd_status = SWD_STATUS_OK;
    }
    return SWD_STATUS_OK;
}

SWD_Status_t Target_ValidatePackage(const Target_Flash_t *target,
                                    const Target_ImagePackage_t *package,
                                    Target_ValidationReport_t *report)
{
    SWD_Status_t status;
    if ((package == NULL) || (package->image == NULL))
        return Validation_Fail(report, TARGET_VALIDATION_INVALID_ARGUMENT);

    status = Target_ValidatePackageMetadata(target, &package->metadata, report);
    if (status != SWD_STATUS_OK) return status;

    if (CRC32_IEEE((const uint8_t *)package->image,
                   package->metadata.image_size) != package->metadata.image_crc32)
        return Validation_Fail(report, TARGET_VALIDATION_BAD_PACKAGE_CRC);

    return SWD_STATUS_OK;
}
