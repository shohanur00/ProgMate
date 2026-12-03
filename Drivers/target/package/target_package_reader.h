#ifndef TARGET_PACKAGE_READER_H
#define TARGET_PACKAGE_READER_H

#include <stdint.h>
#include "target_package_format.h"
#include "Drivers/storage/storage.h"

typedef enum
{
    TARGET_PACKAGE_READER_OK = 0,
    TARGET_PACKAGE_READER_INVALID_ARGUMENT,
    TARGET_PACKAGE_READER_SOURCE_ERROR,
    TARGET_PACKAGE_READER_BAD_HEADER,
    TARGET_PACKAGE_READER_BAD_HEADER_CRC,
    TARGET_PACKAGE_READER_BAD_BOUNDS
} Target_PackageReaderStatus_t;

typedef struct
{
    Target_PackageReaderStatus_t result;
    Storage_Status_t storage_status;
    uint32_t storage_offset;
} Target_PackageReaderReport_t;

typedef struct
{
    const Storage_t *storage;
    Target_PackageHeader_t metadata;
    uint32_t package_base;
    uint32_t image_storage_offset;
} Target_PackageReader_t;

/**
 * Open and validate a PMFW v2 package stored at package_base.
 * Header bytes are read into a bounded 178-byte local buffer; image bytes
 * remain in the backing storage and are never copied by this reader.
 */
Target_PackageReaderStatus_t Target_PackageReader_Open(
    Target_PackageReader_t *reader,
    const Storage_t *storage,
    uint32_t package_base,
    Target_PackageReaderReport_t *report
);

/**
 * Read an image-relative byte range. Physical package/storage offsets are
 * resolved internally and are never exposed to the caller.
 */
Target_PackageReaderStatus_t Target_PackageReader_ReadImage(
    const Target_PackageReader_t *reader,
    uint32_t image_offset,
    uint8_t *buffer,
    uint32_t length,
    Storage_Status_t *source_status
);

#endif /* TARGET_PACKAGE_READER_H */
