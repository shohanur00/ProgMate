#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "target_package_reader.h"
#include "Libraries/crc/crc.h"

static Target_PackageReaderStatus_t Reader_Fail(
    Target_PackageReader_t *reader,
    Target_PackageReaderReport_t *report,
    Target_PackageReaderStatus_t result,
    Storage_Status_t storage_status,
    uint32_t storage_offset)
{
    if (reader != NULL)
    {
        (void)memset(reader, 0, sizeof(*reader));
    }

    if (report != NULL)
    {
        report->result = result;
        report->storage_status = storage_status;
        report->storage_offset = storage_offset;
    }

    return result;
}

Target_PackageReaderStatus_t Target_PackageReader_Open(
    Target_PackageReader_t *reader,
    const Storage_t *storage,
    uint32_t package_base,
    Target_PackageReaderReport_t *report)
{
    uint8_t header_bytes[TARGET_PACKAGE_HEADER_SIZE];
    Target_PackageHeader_t metadata;
    uint32_t calculated_header_crc;
    uint32_t expected_package_size;
    uint32_t image_storage_offset;
    Storage_Status_t storage_status;

    if (report != NULL)
    {
        report->result = TARGET_PACKAGE_READER_INVALID_ARGUMENT;
        report->storage_status = STORAGE_STATUS_OK;
        report->storage_offset = package_base;
    }

    if ((reader == NULL) || (storage == NULL) ||
        (storage->context == NULL) || (storage->read == NULL))
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_INVALID_ARGUMENT,
                           STORAGE_STATUS_INVALID_ARGUMENT, package_base);
    }

    (void)memset(reader, 0, sizeof(*reader));

    if ((package_base > storage->capacity_bytes) ||
        (TARGET_PACKAGE_HEADER_SIZE >
         (storage->capacity_bytes - package_base)))
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_BAD_BOUNDS,
                           STORAGE_STATUS_OUT_OF_RANGE, package_base);
    }

    storage_status = Storage_ReadExact(storage, package_base,
                                       header_bytes,
                                       TARGET_PACKAGE_HEADER_SIZE);
    if (storage_status != STORAGE_STATUS_OK)
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_SOURCE_ERROR,
                           storage_status, package_base);
    }

    /*
     * PMFW v2 specifies little-endian fields. ProgMate's supported STM32
     * targets are little-endian; the packed structure mirrors that format.
     */
    (void)memcpy(&metadata, header_bytes, sizeof(metadata));

    if ((metadata.magic != TARGET_PACKAGE_MAGIC) ||
        (metadata.format_version != TARGET_PACKAGE_FORMAT_VERSION) ||
        (metadata.header_size != TARGET_PACKAGE_HEADER_SIZE) ||
        (metadata.protocol_id != TARGET_PACKAGE_PROTOCOL_SWD) ||
        (metadata.image_size == 0U) ||
        (metadata.image_offset != TARGET_PACKAGE_HEADER_SIZE) ||
        ((metadata.image_size % sizeof(uint32_t)) != 0U) ||
        (metadata.image_size > (UINT32_MAX - metadata.image_offset)))
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_BAD_HEADER,
                           STORAGE_STATUS_OK, package_base);
    }

    expected_package_size = metadata.image_offset + metadata.image_size;
    if ((metadata.package_size != expected_package_size) ||
        (metadata.package_size > (storage->capacity_bytes - package_base)))
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_BAD_BOUNDS,
                           STORAGE_STATUS_OUT_OF_RANGE, package_base);
    }

    /* Validate CRC over all 178 bytes with the CRC field cleared. */
    (void)memset(&header_bytes[offsetof(Target_PackageHeader_t, header_crc32)],
                 0, sizeof(metadata.header_crc32));
    calculated_header_crc = CRC32_IEEE(header_bytes,
                                       TARGET_PACKAGE_HEADER_SIZE);
    if ((metadata.header_crc32 == 0U) ||
        (calculated_header_crc != metadata.header_crc32))
    {
        return Reader_Fail(reader, report,
                           TARGET_PACKAGE_READER_BAD_HEADER_CRC,
                           STORAGE_STATUS_OK, package_base);
    }

    /* package bounds above prove this addition cannot overflow. */
    image_storage_offset = package_base + metadata.image_offset;

    reader->storage = storage;
    reader->metadata = metadata;
    reader->package_base = package_base;
    reader->image_storage_offset = image_storage_offset;

    if (report != NULL)
    {
        report->result = TARGET_PACKAGE_READER_OK;
        report->storage_status = STORAGE_STATUS_OK;
        report->storage_offset = package_base;
    }

    return TARGET_PACKAGE_READER_OK;
}

Target_PackageReaderStatus_t Target_PackageReader_ReadImage(
    const Target_PackageReader_t *reader,
    uint32_t image_offset,
    uint8_t *buffer,
    uint32_t length,
    Storage_Status_t *source_status)
{
    uint32_t storage_offset;
    Storage_Status_t status;

    if (source_status != NULL)
    {
        *source_status = STORAGE_STATUS_OK;
    }

    if ((reader == NULL) || (reader->storage == NULL) ||
        ((buffer == NULL) && (length != 0U)))
    {
        if (source_status != NULL)
        {
            *source_status = STORAGE_STATUS_INVALID_ARGUMENT;
        }
        return TARGET_PACKAGE_READER_INVALID_ARGUMENT;
    }

    if ((image_offset > reader->metadata.image_size) ||
        (length > (reader->metadata.image_size - image_offset)))
    {
        if (source_status != NULL)
        {
            *source_status = STORAGE_STATUS_OUT_OF_RANGE;
        }
        return TARGET_PACKAGE_READER_BAD_BOUNDS;
    }

    if (length == 0U)
    {
        return TARGET_PACKAGE_READER_OK;
    }

    /* Open() established package bounds; this checks the relative range. */
    storage_offset = reader->image_storage_offset + image_offset;
    status = Storage_ReadExact(reader->storage, storage_offset, buffer, length);
    if (status != STORAGE_STATUS_OK)
    {
        if (source_status != NULL)
        {
            *source_status = status;
        }
        return TARGET_PACKAGE_READER_SOURCE_ERROR;
    }

    return TARGET_PACKAGE_READER_OK;
}
