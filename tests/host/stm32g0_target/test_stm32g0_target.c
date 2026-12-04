#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "Drivers/target/stm32/stm32g0/stm32g0_target.h"
#include "Drivers/target/stm32/stm32g0/stm32g0_flash.h"
#include "Drivers/swd/mem/swd_mem.h"
#include "Drivers/timecore/timecore.h"
#include "Drivers/target/target_validation.h"
#include "Drivers/swd/test/target_image.h"

#define TEST_CPUID_ADDRESS       0xE000ED00UL
#define TEST_DBGMCU_IDCODE_ADDR  0x40015800UL
#define TEST_FLASH_SIZE_ADDRESS  0x1FFF75E0UL

#define TEST_DEVICE_ID_G030      0x0466UL
#define TEST_FLASH_SIZE_KB       32UL
#define TEST_FLASH_MAX_BYTES     (64UL * 1024UL)
#define TEST_SRAM_SIZE_BYTES     (8UL * 1024UL)

static uint32_t s_dp_idcode;
static uint32_t s_cpuid;
static uint32_t s_dbgmcu_idcode;
static uint32_t s_flash_size_kb;
static uint32_t s_fail_read_address;
static SWD_Status_t s_read_failure_status;

static void Test_SetIdentity(uint32_t device_id, uint32_t revision_id,
                             uint32_t flash_size_kb)
{
    s_dp_idcode = 0x0BC11477UL;
    s_cpuid = 0x410CC601UL;
    s_dbgmcu_idcode = ((revision_id & 0xFFFFUL) << 16U) |
                      (device_id & 0x0FFFUL);
    s_flash_size_kb = flash_size_kb;
    s_fail_read_address = 0U;
    s_read_failure_status = SWD_STATUS_OK;
}

static STM32G0_FlashContext_t Test_MakeStaleContext(void)
{
    STM32G0_FlashContext_t context =
    {
        .flash_size_bytes = 16UL * 1024UL,
        .max_flash_bytes = TEST_FLASH_MAX_BYTES,
        .sram_size_bytes = TEST_SRAM_SIZE_BYTES,
        .page_size_bytes = 2048UL,
        .bank_layout = STM32G0_BANK_LAYOUT_SINGLE
    };

    return context;
}

uint32_t TimeCore_GetTick(void)
{
    return 0U;
}

SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode)
{
    if (idcode == NULL) { return SWD_STATUS_INVALID_PARAM; }
    *idcode = s_dp_idcode;
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Mem_Init(void)
{
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Mem_Read32(uint32_t address, uint32_t *value)
{
    if (value == NULL) { return SWD_STATUS_INVALID_PARAM; }
    if ((s_fail_read_address != 0U) && (address == s_fail_read_address))
        return s_read_failure_status;

    switch (address)
    {
        case TEST_CPUID_ADDRESS:
            *value = s_cpuid;
            return SWD_STATUS_OK;

        case TEST_DBGMCU_IDCODE_ADDR:
            *value = s_dbgmcu_idcode;
            return SWD_STATUS_OK;

        case TEST_FLASH_SIZE_ADDRESS:
            *value = s_flash_size_kb;
            return SWD_STATUS_OK;

        default:
            return SWD_STATUS_INVALID_PARAM;
    }
}

SWD_Status_t SWD_Mem_Write32(uint32_t address, uint32_t value)
{
    (void)address;
    (void)value;
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Mem_ReadBlock(uint32_t address, uint32_t *buffer,
                               uint32_t words)
{
    (void)address;
    (void)buffer;
    (void)words;
    return SWD_STATUS_INVALID_PARAM;
}

SWD_Status_t SWD_Mem_WriteBlock(uint32_t address, const uint32_t *buffer,
                                uint32_t words)
{
    (void)address;
    (void)buffer;
    (void)words;
    return SWD_STATUS_INVALID_PARAM;
}

static SWD_Status_t Test_ReadIdentity(STM32G0_FlashContext_t *context,
                                      Target_RuntimeInfo_t *info)
{
    return STM32G0_FlashTarget.ops->read_identity(context, info);
}

static void Test_ValidG030F6Identity(void)
{
    STM32G0_FlashContext_t context = {0};
    Target_RuntimeInfo_t info = {0};

    Test_SetIdentity(TEST_DEVICE_ID_G030, 0x1000UL, TEST_FLASH_SIZE_KB);

    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_OK);

    assert(info.dp_idcode == s_dp_idcode);
    assert(info.cpuid == s_cpuid);
    assert(info.dbg_idcode == s_dbgmcu_idcode);
    assert(info.device_id == TEST_DEVICE_ID_G030);
    assert(info.revision_id == 0x1000UL);
    assert(info.flash_size_bytes == 32UL * 1024UL);
    assert(info.sram_start_address == STM32G0_SRAM_START);
    assert(info.sram_size_bytes == TEST_SRAM_SIZE_BYTES);

    assert(context.flash_size_bytes == 32UL * 1024UL);
    assert(context.max_flash_bytes == 32UL * 1024UL);
    assert(context.sram_size_bytes == TEST_SRAM_SIZE_BYTES);
    assert(context.page_size_bytes == STM32G0_FLASH_ERASE_UNIT);
    assert(context.bank_layout == STM32G0_BANK_LAYOUT_SINGLE);

    /* Descriptor maximum spans the supported G030 x6/x8 family. */
    assert(STM32G0_FlashTarget.flash_size == TEST_FLASH_MAX_BYTES);
    assert(STM32G0_FlashTarget.sram_size == context.sram_size_bytes);
    assert(STM32G0_FlashTarget.erase_unit_bytes == context.page_size_bytes);
}

static void Test_UnknownDeviceRejectedAndCleared(void)
{
    STM32G0_FlashContext_t context = Test_MakeStaleContext();
    Target_RuntimeInfo_t info = {0};

    Test_SetIdentity(0x0BADUL, 0x1234UL, TEST_FLASH_SIZE_KB);

    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_INVALID_PARAM);
    assert(context.flash_size_bytes == 0U);
    assert(context.max_flash_bytes == 0U);
    assert(context.sram_size_bytes == 0U);
    assert(context.page_size_bytes == 0U);
    assert(context.bank_layout == STM32G0_BANK_LAYOUT_UNKNOWN);
    assert(info.flash_size_bytes == 0U);
    assert(info.device_id == 0x0BADUL);
}

static void Test_UnsupportedFlashSizeRejectedAndCleared(void)
{
    STM32G0_FlashContext_t context = Test_MakeStaleContext();
    Target_RuntimeInfo_t info = {0};

    Test_SetIdentity(TEST_DEVICE_ID_G030, 0x1000UL, 48UL);

    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_INVALID_PARAM);
    assert(context.flash_size_bytes == 0U);
    assert(context.max_flash_bytes == 0U);
    assert(context.sram_size_bytes == 0U);
    assert(context.page_size_bytes == 0U);
    assert(context.bank_layout == STM32G0_BANK_LAYOUT_UNKNOWN);
    assert(info.flash_size_bytes == 0U);
}


static void Test_ValidG030X8Identity(void)
{
    STM32G0_FlashContext_t context = {0};
    Target_RuntimeInfo_t info = {0};

    Test_SetIdentity(TEST_DEVICE_ID_G030, 0x1000UL, 64UL);
    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_OK);

    assert(info.flash_size_bytes == 64UL * 1024UL);
    assert(info.sram_size_bytes == TEST_SRAM_SIZE_BYTES);
    assert(context.flash_size_bytes == 64UL * 1024UL);
    assert(context.max_flash_bytes == 64UL * 1024UL);
    assert(context.sram_size_bytes == TEST_SRAM_SIZE_BYTES);
    assert(context.page_size_bytes == STM32G0_FLASH_ERASE_UNIT);
    assert(context.bank_layout == STM32G0_BANK_LAYOUT_SINGLE);
    assert(STM32G0_FlashTarget.flash_size == TEST_FLASH_MAX_BYTES);
    assert(STM32G0_FlashTarget.sram_size == TEST_SRAM_SIZE_BYTES);
}

static void Test_G030F6PackageMetadataUnchanged(void)
{
    Target_ValidationReport_t report = {0};

    Test_SetIdentity(TEST_DEVICE_ID_G030, 0x1000UL, 32UL);
    assert(Target_ValidatePackageMetadata(&STM32G0_FlashTarget,
                                          &g_target_package.metadata,
                                          &report) == SWD_STATUS_OK);
    assert(report.result == TARGET_VALIDATION_PASS);
    assert(report.actual.flash_size_bytes == 32UL * 1024UL);
    assert(report.actual.sram_size_bytes == TEST_SRAM_SIZE_BYTES);
}

static void Test_FailedReprobeClearsPreviousSelection(void)
{
    STM32G0_FlashContext_t context = {0};
    Target_RuntimeInfo_t info = {0};

    Test_SetIdentity(TEST_DEVICE_ID_G030, 0x1000UL, TEST_FLASH_SIZE_KB);
    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_OK);
    assert(context.flash_size_bytes == 32UL * 1024UL);

    /* Fail after DPIDR, at the DBGMCU identity read. */
    s_fail_read_address = TEST_DBGMCU_IDCODE_ADDR;
    s_read_failure_status = SWD_STATUS_NO_ACK;

    assert(Test_ReadIdentity(&context, &info) == SWD_STATUS_NO_ACK);
    assert(context.flash_size_bytes == 0U);
    assert(context.max_flash_bytes == 0U);
    assert(context.sram_size_bytes == 0U);
    assert(context.page_size_bytes == 0U);
    assert(context.bank_layout == STM32G0_BANK_LAYOUT_UNKNOWN);
    assert(info.dp_idcode == s_dp_idcode);
    assert(info.cpuid == s_cpuid);
    assert(info.dbg_idcode == 0U);
    assert(info.flash_size_bytes == 0U);
    assert(info.sram_size_bytes == 0U);
}

int main(void)
{
    Test_ValidG030F6Identity();
    Test_ValidG030X8Identity();
    Test_G030F6PackageMetadataUnchanged();
    Test_UnknownDeviceRejectedAndCleared();
    Test_UnsupportedFlashSizeRejectedAndCleared();
    Test_FailedReprobeClearsPreviousSelection();

    puts("STM32G0 target identity host tests passed.");
    return 0;
}
