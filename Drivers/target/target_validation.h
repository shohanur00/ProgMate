#ifndef TARGET_VALIDATION_H
#define TARGET_VALIDATION_H
#include "target_flash.h"
#include "package/target_package.h"

typedef enum
{
    TARGET_VALIDATION_PASS = 0,
    TARGET_VALIDATION_INVALID_ARGUMENT,
    TARGET_VALIDATION_BAD_PACKAGE,
    TARGET_VALIDATION_BAD_PACKAGE_CRC,
    TARGET_VALIDATION_PROTOCOL_MISMATCH,
    TARGET_VALIDATION_REGISTRY_MISMATCH,
    TARGET_VALIDATION_DPIDR_MISMATCH,
    TARGET_VALIDATION_CPUID_MISMATCH,
    TARGET_VALIDATION_DEVICE_ID_MISMATCH,
    TARGET_VALIDATION_REVISION_MISMATCH,
    TARGET_VALIDATION_FLASH_SIZE_MISMATCH,
    TARGET_VALIDATION_MEMORY_MAP_MISMATCH,
    TARGET_VALIDATION_FLASH_GEOMETRY_MISMATCH,
    TARGET_VALIDATION_CAPABILITY_MISMATCH,
    TARGET_VALIDATION_IDENTITY_READ_ERROR
} Target_ValidationResult_t;

typedef struct
{
    Target_ValidationResult_t result;
    SWD_Status_t swd_status;
    Target_RuntimeInfo_t actual;
} Target_ValidationReport_t;

const char *Target_ValidationResultName(Target_ValidationResult_t result);

/* Metadata/target checks without dereferencing an image pointer. */
SWD_Status_t Target_ValidatePackageMetadata(const Target_Flash_t *target,
                                            const Target_PackageHeader_t *metadata,
                                            Target_ValidationReport_t *report);

/* Legacy RAM-package validation, including one-shot image CRC. */
/* Requires SWD connect, debug/system power-up and SWD_Mem_Init() first. */
SWD_Status_t Target_ValidatePackage(const Target_Flash_t *target,
                                    const Target_ImagePackage_t *package,
                                    Target_ValidationReport_t *report);
#endif /* TARGET_VALIDATION_H */
