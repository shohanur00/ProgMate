#include "usb/app/usb_command_swd_target.h"
#include "swd/swd.h"
#include "swd/mem/swd_mem.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static SWD_Status_t g_swd_result;
static SWD_Status_t g_identity_result;
static uint32_t g_sequence;
static uint32_t g_identity_calls;

enum
{
    STEP_INIT = 1U,
    STEP_CONNECT,
    STEP_DPIDR,
    STEP_POWER,
    STEP_MEM_INIT,
    STEP_IDENTITY
};

SWD_Status_t SWD_Init(void)
{
    assert(g_sequence == 0U);
    g_sequence = STEP_INIT;
    return g_swd_result;
}

SWD_Status_t SWD_Connect(void)
{
    assert(g_sequence == STEP_INIT);
    g_sequence = STEP_CONNECT;
    return g_swd_result;
}

SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode)
{
    assert(g_sequence == STEP_CONNECT);
    g_sequence = STEP_DPIDR;
    if (idcode != NULL) *idcode = 0x0BC11477UL;
    return g_swd_result;
}

SWD_Status_t SWD_RequestDebugSystemPower(void)
{
    assert(g_sequence == STEP_DPIDR);
    g_sequence = STEP_POWER;
    return g_swd_result;
}

SWD_Status_t SWD_Mem_Init(void)
{
    assert(g_sequence == STEP_POWER);
    g_sequence = STEP_MEM_INIT;
    return g_swd_result;
}

static SWD_Status_t ReadIdentity(void *context, Target_RuntimeInfo_t *info)
{
    (void)context;
    assert(g_sequence == STEP_MEM_INIT);
    g_sequence = STEP_IDENTITY;
    g_identity_calls++;

    if (g_identity_result != SWD_STATUS_OK) return g_identity_result;

    info->dp_idcode = 0x0BC11477UL;
    info->cpuid = 0x410CC601UL;
    info->dbg_idcode = 0x10016466UL;
    info->device_id = 0x0466UL;
    info->revision_id = 0x1001UL;
    info->flash_size_bytes = 32UL * 1024UL;
    info->sram_start_address = 0x20000000UL;
    info->sram_size_bytes = 8UL * 1024UL;
    return SWD_STATUS_OK;
}

static const Target_FlashOps_t g_ops =
{
    .read_identity = ReadIdentity
};

static const Target_Flash_t g_target =
{
    .vendor_id = 0x0001U,
    .family_id = 0x0001U,
    .algorithm_id = 0x0001U,
    .ops = &g_ops,
    .context = NULL
};

static void ResetMocks(void)
{
    g_swd_result = SWD_STATUS_OK;
    g_identity_result = SWD_STATUS_OK;
    g_sequence = 0U;
    g_identity_calls = 0U;
}

static void TestSuccessfulLiveRead(void)
{
    USB_CommandSwdTargetInfo_t provider;
    USB_CommandTargetInfo_t info;

    ResetMocks();
    USB_CommandSwdTargetInfo_Init(&provider, &g_target);

    assert(USB_CommandSwdTargetInfo_Provide(&provider, &info) ==
           USB_COMMAND_STATUS_OK);
    assert(g_sequence == STEP_IDENTITY);
    assert(g_identity_calls == 1U);
    assert(info.vendor_id == g_target.vendor_id);
    assert(info.family_id == g_target.family_id);
    assert(info.algorithm_id == g_target.algorithm_id);
    assert(info.runtime.dp_idcode == 0x0BC11477UL);
    assert(info.runtime.flash_size_bytes == 32UL * 1024UL);
}

static void TestMissingTarget(void)
{
    USB_CommandSwdTargetInfo_t provider;
    USB_CommandTargetInfo_t info;

    ResetMocks();
    USB_CommandSwdTargetInfo_Init(&provider, NULL);
    assert(USB_CommandSwdTargetInfo_Provide(&provider, &info) ==
           USB_COMMAND_STATUS_NOT_READY);
    assert(g_sequence == 0U);
}

static void TestSwdFailureStopsSequence(void)
{
    USB_CommandSwdTargetInfo_t provider;
    USB_CommandTargetInfo_t info;

    ResetMocks();
    g_swd_result = SWD_STATUS_TIMEOUT;
    USB_CommandSwdTargetInfo_Init(&provider, &g_target);

    assert(USB_CommandSwdTargetInfo_Provide(&provider, &info) ==
           USB_COMMAND_STATUS_OPERATION_FAILED);
    assert(g_sequence == STEP_INIT);
    assert(g_identity_calls == 0U);
    assert(info.runtime.dp_idcode == 0U);
}

static void TestIdentityFailureDoesNotPublishPartialInfo(void)
{
    USB_CommandSwdTargetInfo_t provider;
    USB_CommandTargetInfo_t info;

    ResetMocks();
    g_identity_result = SWD_STATUS_FAULT;
    USB_CommandSwdTargetInfo_Init(&provider, &g_target);

    assert(USB_CommandSwdTargetInfo_Provide(&provider, &info) ==
           USB_COMMAND_STATUS_OPERATION_FAILED);
    assert(g_sequence == STEP_IDENTITY);
    assert(info.vendor_id == 0U);
    assert(info.runtime.dp_idcode == 0U);
}

int main(void)
{
    TestSuccessfulLiveRead();
    TestMissingTarget();
    TestSwdFailureStopsSequence();
    TestIdentityFailureDoesNotPublishPartialInfo();
    puts("USB command SWD target tests: PASS");
    return 0;
}
