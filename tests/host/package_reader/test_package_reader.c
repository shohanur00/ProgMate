#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "Drivers/target/package/target_package_reader.h"
#include "crc/crc.h"

typedef struct
{
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t fail_offset;
    uint8_t fail_enabled;
} TestStorage_t;

static Storage_Status_t TestStorage_Read(
    void *context, uint32_t offset, uint8_t *buffer,
    uint32_t length, uint32_t *bytes_read)
{
    TestStorage_t *test = (TestStorage_t *)context;

    *bytes_read = 0U;
    if (test->fail_enabled != 0U && offset >= test->fail_offset)
        return STORAGE_STATUS_IO_ERROR;
    if (offset > test->capacity || length > test->capacity - offset)
        return STORAGE_STATUS_OUT_OF_RANGE;

    memcpy(buffer, &test->bytes[offset], length);
    *bytes_read = length;
    return STORAGE_STATUS_OK;
}

static void BuildPackage(uint8_t *storage_bytes, uint32_t base)
{
    Target_PackageHeader_t header;
    const uint8_t image[8] = {0x10U, 0x11U, 0x12U, 0x13U,
                              0x14U, 0x15U, 0x16U, 0x17U};

    memset(&header, 0, sizeof(header));
    header.magic = TARGET_PACKAGE_MAGIC;
    header.format_version = TARGET_PACKAGE_FORMAT_VERSION;
    header.header_size = TARGET_PACKAGE_HEADER_SIZE;
    header.package_size = TARGET_PACKAGE_HEADER_SIZE + sizeof(image);
    header.image_offset = TARGET_PACKAGE_HEADER_SIZE;
    header.image_size = sizeof(image);
    header.protocol_id = TARGET_PACKAGE_PROTOCOL_SWD;
    header.header_crc32 = 0U;
    header.header_crc32 = CRC32_IEEE((const uint8_t *)&header, sizeof(header));

    memcpy(&storage_bytes[base], &header, sizeof(header));
    memcpy(&storage_bytes[base + header.image_offset], image, sizeof(image));
}

static void Test_OpenAndRelativeRead(void)
{
    uint8_t bytes[256] = {0U};
    uint8_t image[8] = {0U};
    TestStorage_t context = {bytes, sizeof(bytes), 0U, 0U};
    Storage_t storage = {&context, sizeof(bytes), TestStorage_Read};
    Target_PackageReader_t reader;
    Target_PackageReaderReport_t report;
    Storage_Status_t source_status;

    BuildPackage(bytes, 13U);
    assert(Target_PackageReader_Open(&reader, &storage, 13U, &report) ==
           TARGET_PACKAGE_READER_OK);
    assert(reader.image_storage_offset == 13U + TARGET_PACKAGE_HEADER_SIZE);
    assert(reader.metadata.image_size == sizeof(image));

    assert(Target_PackageReader_ReadImage(&reader, 2U, image, 4U,
                                          &source_status) ==
           TARGET_PACKAGE_READER_OK);
    assert(image[0] == 0x12U && image[3] == 0x15U);
}

static void Test_BadHeaderCrc(void)
{
    uint8_t bytes[256] = {0U};
    TestStorage_t context = {bytes, sizeof(bytes), 0U, 0U};
    Storage_t storage = {&context, sizeof(bytes), TestStorage_Read};
    Target_PackageReader_t reader;
    Target_PackageReaderReport_t report;

    BuildPackage(bytes, 0U);
    bytes[12] ^= 0x01U;
    assert(Target_PackageReader_Open(&reader, &storage, 0U, &report) ==
           TARGET_PACKAGE_READER_BAD_HEADER_CRC);
}

static void Test_BoundsAndSourceFailure(void)
{
    uint8_t bytes[256] = {0U};
    uint8_t output[8];
    TestStorage_t context = {bytes, sizeof(bytes), 0U, 0U};
    Storage_t storage = {&context, sizeof(bytes), TestStorage_Read};
    Target_PackageReader_t reader;
    Target_PackageReaderReport_t report;
    Storage_Status_t source_status;

    BuildPackage(bytes, 0U);
    assert(Target_PackageReader_Open(&reader, &storage, 250U, &report) ==
           TARGET_PACKAGE_READER_BAD_BOUNDS);
    assert(Target_PackageReader_Open(&reader, &storage, 0U, &report) ==
           TARGET_PACKAGE_READER_OK);

    assert(Target_PackageReader_ReadImage(&reader, 7U, output, 2U,
                                          &source_status) ==
           TARGET_PACKAGE_READER_BAD_BOUNDS);

    context.fail_enabled = 1U;
    context.fail_offset = TARGET_PACKAGE_HEADER_SIZE;
    assert(Target_PackageReader_ReadImage(&reader, 0U, output, sizeof(output),
                                          &source_status) ==
           TARGET_PACKAGE_READER_SOURCE_ERROR);
    assert(source_status == STORAGE_STATUS_IO_ERROR);
}

int main(void)
{
    Test_OpenAndRelativeRead();
    Test_BadHeaderCrc();
    Test_BoundsAndSourceFailure();
    puts("package reader host tests: PASS");
    return 0;
}
