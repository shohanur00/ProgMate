#include "usb/app/usb_command_app.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t ReadU32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8U) |
           ((uint32_t)data[2] << 16U) |
           ((uint32_t)data[3] << 24U);
}

static USB_CommandStatus_t ProvideTargetInfo(
    void *context, USB_CommandTargetInfo_t *info)
{
    uint32_t *calls = (uint32_t *)context;
    (*calls)++;
    info->vendor_id = 0x0020U;
    info->family_id = 0x0001U;
    info->algorithm_id = 0x0002U;
    info->runtime.dp_idcode = 0x0BC11477UL;
    info->runtime.cpuid = 0x410CC601UL;
    info->runtime.dbg_idcode = 0x10016466UL;
    info->runtime.device_id = 0x0466UL;
    info->runtime.revision_id = 0x1001UL;
    info->runtime.flash_size_bytes = 32UL * 1024UL;
    info->runtime.sram_start_address = 0x20000000UL;
    info->runtime.sram_size_bytes = 8UL * 1024UL;
    return USB_COMMAND_STATUS_OK;
}

static void TestInfoCommand(void)
{
    USB_CommandApp_t app;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint16_t response_length = 0U;

    USB_CommandApp_Init(&app, 1U, 2U, 345U, NULL, NULL);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_OK);
    assert(response_length == 17U);
    assert(memcmp(response, "PM01", 4U) == 0);
    assert(response[4] == USB_COMMAND_PROTOCOL_VERSION);
    assert(ReadU32(&response[5]) == 1U);
    assert(ReadU32(&response[9]) == 2U);
    assert(ReadU32(&response[13]) == 345U);
}

static void TestTargetInfoCommand(void)
{
    USB_CommandApp_t app;
    USB_CommandTargetInfo_t unused;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint16_t response_length = 0U;
    uint32_t provider_calls = 0U;
    (void)unused;

    USB_CommandApp_Init(&app, 1U, 0U, 1U, ProvideTargetInfo, &provider_calls);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_TARGET_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_OK);
    assert(provider_calls == 1U);
    assert(response_length == 38U);
    assert(response[0] == 0x20U && response[1] == 0x00U);
    assert(response[2] == 0x01U && response[3] == 0x00U);
    assert(response[4] == 0x02U && response[5] == 0x00U);
    assert(ReadU32(&response[6]) == 0x0BC11477UL);
    assert(ReadU32(&response[10]) == 0x410CC601UL);
    assert(ReadU32(&response[14]) == 0x10016466UL);
    assert(ReadU32(&response[18]) == 0x0466UL);
    assert(ReadU32(&response[22]) == 0x1001UL);
    assert(ReadU32(&response[26]) == 32UL * 1024UL);
    assert(ReadU32(&response[30]) == 0x20000000UL);
    assert(ReadU32(&response[34]) == 8UL * 1024UL);
}

static void TestTargetNotReadyAndInvalidRequests(void)
{
    USB_CommandApp_t app;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint8_t request = 0xAAU;
    uint16_t response_length = 99U;

    USB_CommandApp_Init(&app, 1U, 0U, 1U, NULL, NULL);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_TARGET_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_NOT_READY);
    assert(response_length == 0U);

    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_INFO, &request, 1U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_LENGTH);
    assert(response_length == 0U);

    assert(USB_CommandApp_Dispatch(&app, 0x55U, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_COMMAND);
    assert(USB_CommandApp_Dispatch(NULL, USB_COMMAND_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_ARGUMENT);
}

int main(void)
{
    TestInfoCommand();
    TestTargetInfoCommand();
    TestTargetNotReadyAndInvalidRequests();
    puts("USB command application tests: PASS");
    return 0;
}
