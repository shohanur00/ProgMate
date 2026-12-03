#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "swd/program/swd_program.h"
#include "target/target_registry.h"
#include "target/cortex_m/cortex_m_core.h"
#include "crc/crc.h"

#define IMAGE_BYTES 64U
#define TARGET_FLASH_BYTES 65536U

typedef struct
{
    const uint8_t *image;
    uint32_t read_calls;
    uint32_t fail_on_call;
    uint32_t mutate_on_call;
} SourceContext_t;

typedef struct
{
    uint8_t flash[TARGET_FLASH_BYTES];
    uint32_t unlock_count;
    uint32_t lock_count;
    uint32_t erase_count;
    uint32_t program_count;
} FakeTargetContext_t;

static FakeTargetContext_t s_target_context;

static Storage_Status_t Source_Read(void *context, uint32_t offset,
                                    uint8_t *buffer, uint32_t length,
                                    uint32_t *bytes_read)
{
    SourceContext_t *source = (SourceContext_t *)context;
    source->read_calls++;
    *bytes_read = 0U;
    if ((source->fail_on_call != 0U) &&
        (source->read_calls >= source->fail_on_call))
    {
        return STORAGE_STATUS_IO_ERROR;
    }
    if ((source->mutate_on_call != 0U) &&
        (source->read_calls == source->mutate_on_call))
    {
        ((uint8_t *)source->image)[0] ^= 0xFFU;
    }
    memcpy(buffer, &source->image[offset], length);
    *bytes_read = length;
    return STORAGE_STATUS_OK;
}

static SWD_Status_t Fake_ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    (void)context;
    memset(info, 0, sizeof(*info));
    info->flash_size_bytes = TARGET_FLASH_BYTES;
    info->sram_start_address = 0x20000000UL;
    info->sram_size_bytes = 8192U;
    return SWD_STATUS_OK;
}

static SWD_Status_t Fake_Unlock(void *context)
{
    ((FakeTargetContext_t *)context)->unlock_count++;
    return SWD_STATUS_OK;
}

static SWD_Status_t Fake_Lock(void *context)
{
    ((FakeTargetContext_t *)context)->lock_count++;
    return SWD_STATUS_OK;
}

static SWD_Status_t Fake_Erase(void *context, Target_FlashEraseMode_t mode,
                               uint32_t address, uint32_t size)
{
    FakeTargetContext_t *target = (FakeTargetContext_t *)context;
    (void)mode;
    (void)address;
    (void)size;
    target->erase_count++;
    memset(target->flash, 0xFF, sizeof(target->flash));
    return SWD_STATUS_OK;
}

static SWD_Status_t Fake_Program(void *context, uint32_t address,
                                 const uint32_t *data, uint32_t words)
{
    FakeTargetContext_t *target = (FakeTargetContext_t *)context;
    uint32_t offset = address - 0x08000000UL;
    target->program_count++;
    memcpy(&target->flash[offset], data, words * sizeof(uint32_t));
    return SWD_STATUS_OK;
}

static SWD_Status_t Fake_Verify(void *context, uint32_t address,
                                const uint32_t *data, uint32_t words,
                                uint32_t *mismatches)
{
    FakeTargetContext_t *target = (FakeTargetContext_t *)context;
    uint32_t offset = address - 0x08000000UL;
    uint32_t i;
    *mismatches = 0U;
    for (i = 0U; i < words; i++)
    {
        if (memcmp(&target->flash[offset + (i * sizeof(uint32_t))],
                   &data[i], sizeof(uint32_t)) != 0)
            (*mismatches)++;
    }
    return SWD_STATUS_OK;
}

static const Target_FlashOps_t s_ops =
{
    Fake_ReadIdentity, Fake_Unlock, Fake_Lock, Fake_Erase,
    Fake_Program, Fake_Verify
};

static const Target_Flash_t s_descriptor =
{
    0x0001U, 0x0001U, 0x0001U, 8U,
    0x08000000UL, TARGET_FLASH_BYTES,
    0x20000000UL, 8192U, 1024U,
    TARGET_CAP_SWD | TARGET_CAP_MASS_ERASE | TARGET_CAP_PAGE_ERASE |
        TARGET_CAP_VERIFY,
    &s_ops, &s_target_context
};

const Target_Flash_t *Target_Registry_Find(uint16_t vendor, uint16_t family,
                                           uint16_t algorithm)
{
    if ((vendor == s_descriptor.vendor_id) &&
        (family == s_descriptor.family_id) &&
        (algorithm == s_descriptor.algorithm_id))
    {
        return &s_descriptor;
    }
    return NULL;
}

SWD_Status_t CortexM_Halt(void) { return SWD_STATUS_OK; }
SWD_Status_t CortexM_ResetAndRun(void) { return SWD_STATUS_OK; }

static void ResetTarget(void)
{
    memset(&s_target_context, 0, sizeof(s_target_context));
}

static void BuildMetadata(Target_PackageHeader_t *meta,
                          const uint8_t *image, uint32_t image_size)
{
    memset(meta, 0, sizeof(*meta));
    meta->magic = TARGET_PACKAGE_MAGIC;
    meta->format_version = TARGET_PACKAGE_FORMAT_VERSION;
    meta->header_size = TARGET_PACKAGE_HEADER_SIZE;
    meta->package_size = TARGET_PACKAGE_HEADER_SIZE + image_size;
    meta->image_offset = TARGET_PACKAGE_HEADER_SIZE;
    meta->image_size = image_size;
    meta->image_crc32 = CRC32_IEEE(image, image_size);
    meta->target_vendor_id = 0x0001U;
    meta->target_family_id = 0x0001U;
    meta->protocol_id = TARGET_PACKAGE_PROTOCOL_SWD;
    meta->algorithm_id = 0x0001U;
    meta->flash_start_address = 0x08000000UL;
    meta->flash_size_bytes = TARGET_FLASH_BYTES;
    meta->sram_start_address = 0x20000000UL;
    meta->sram_size_bytes = 8192U;
    meta->erase_unit_bytes = 1024U;
    meta->program_unit_bytes = 8U;
    meta->package_flags = TARGET_PACKAGE_FLAG_MASS_ERASE |
                          TARGET_PACKAGE_FLAG_VERIFY;
    strcpy(meta->firmware_name, "host-test");
    strcpy(meta->target_name, "fake-target");
    meta->header_crc32 = 0U;
    meta->header_crc32 = CRC32_IEEE((const uint8_t *)meta, sizeof(*meta));
}

static SWD_Status_t RunCase(SourceContext_t *source,
                            Target_PackageHeader_t *metadata,
                            SWD_Program_Report_t *report,
                            uint32_t *mismatches)
{
    Storage_t storage;
    Target_PackageReader_t reader;
    uint32_t workspace[4]; /* 16 bytes, a multiple of 8-byte program unit. */
    storage.context = source;
    storage.capacity_bytes = metadata->image_size;
    storage.read = Source_Read;
    memset(&reader, 0, sizeof(reader));
    reader.storage = &storage;
    reader.metadata = *metadata;
    reader.image_storage_offset = 0U;
    return SWD_Program_PackageReader(&reader, workspace, sizeof(workspace),
                                     mismatches, NULL, report);
}

static void Test_CrcMismatchDoesNotErase(void)
{
    uint8_t image[IMAGE_BYTES];
    SourceContext_t source = {image, 0U, 0U, 0U};
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0x5A, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    metadata.image_crc32 ^= 1U;
    metadata.header_crc32 = 0U;
    metadata.header_crc32 = CRC32_IEEE((const uint8_t *)&metadata, sizeof(metadata));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_CRC_FAIL);
    assert(s_target_context.erase_count == 0U);
    assert(s_target_context.unlock_count == 0U);
    assert(report.phase == SWD_PROGRAM_PHASE_CRC_SCAN);
}

static void Test_PrescanReadFailureDoesNotErase(void)
{
    uint8_t image[IMAGE_BYTES];
    SourceContext_t source = {image, 0U, 1U, 0U};
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0xA5, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_SOURCE_ERROR);
    assert(s_target_context.erase_count == 0U);
    assert(s_target_context.unlock_count == 0U);
    assert(report.phase == SWD_PROGRAM_PHASE_CRC_SCAN);
    assert(report.image_offset_bytes == 0U);
    assert(report.source_status == STORAGE_STATUS_IO_ERROR);
}

static void Test_ProgramReadFailureLocksFlash(void)
{
    uint8_t image[IMAGE_BYTES];
    SourceContext_t source = {image, 0U, 5U, 0U}; /* 4 CRC reads, fail first program read. */
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0x3C, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_SOURCE_ERROR);
    assert(s_target_context.erase_count == 1U);
    assert(s_target_context.lock_count == 1U);
    assert(report.phase == SWD_PROGRAM_PHASE_PROGRAM);
    assert(report.image_offset_bytes == 0U);
}


static void Test_VerifyReadFailureReturnsSourceError(void)
{
    uint8_t image[IMAGE_BYTES];
    /* 4 CRC reads + 4 program reads; fail on the first verify read. */
    SourceContext_t source = {image, 0U, 9U, 0U};
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0x69, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_SOURCE_ERROR);
    assert(s_target_context.erase_count == 1U);
    assert(s_target_context.program_count == 4U);
    assert(s_target_context.lock_count == 1U);
    assert(report.phase == SWD_PROGRAM_PHASE_VERIFY);
    assert(report.image_offset_bytes == 0U);
    assert(report.source_status == STORAGE_STATUS_IO_ERROR);
}


static void Test_SourceMutationDuringProgramIsDetected(void)
{
    uint8_t image[IMAGE_BYTES];
    /* First 4 reads are the CRC pre-scan; mutate on first program read. */
    SourceContext_t source = {image, 0U, 0U, 5U};
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0x96, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_CRC_FAIL);
    assert(s_target_context.erase_count == 1U);
    assert(s_target_context.program_count == 4U);
    assert(s_target_context.lock_count == 1U);
    assert(report.phase == SWD_PROGRAM_PHASE_PROGRAM);
    assert(report.status == SWD_STATUS_CRC_FAIL);
}

static void Test_StreamingSuccess(void)
{
    uint8_t image[IMAGE_BYTES];
    SourceContext_t source = {image, 0U, 0U, 0U};
    Target_PackageHeader_t metadata;
    SWD_Program_Report_t report;
    uint32_t mismatches;
    memset(image, 0xC3, sizeof(image));
    BuildMetadata(&metadata, image, sizeof(image));
    ResetTarget();

    assert(RunCase(&source, &metadata, &report, &mismatches) == SWD_STATUS_OK);
    assert(s_target_context.erase_count == 1U);
    assert(s_target_context.program_count == 4U);
    assert(s_target_context.lock_count == 1U);
    assert(mismatches == 0U);
}

int main(void)
{
    Test_CrcMismatchDoesNotErase();
    Test_PrescanReadFailureDoesNotErase();
    Test_ProgramReadFailureLocksFlash();
    Test_VerifyReadFailureReturnsSourceError();
    Test_SourceMutationDuringProgramIsDetected();
    Test_StreamingSuccess();
    puts("streaming program host tests: PASS");
    return 0;
}
