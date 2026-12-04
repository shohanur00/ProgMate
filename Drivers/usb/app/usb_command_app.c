#include "usb_command_app.h"

#include <stddef.h>
#include <string.h>

#define USB_COMMAND_APP_INFO_DATA_SIZE       17U
#define USB_COMMAND_APP_TARGET_INFO_SIZE    38U

static void USB_CommandApp_WriteU16(uint8_t *destination, uint16_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
}

static void USB_CommandApp_WriteU32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
    destination[2] = (uint8_t)(value >> 16U);
    destination[3] = (uint8_t)(value >> 24U);
}

void USB_CommandApp_Init(
    USB_CommandApp_t *app,
    uint32_t version_major,
    uint32_t version_minor,
    uint32_t version_build,
    USB_CommandTargetInfoProvider_t target_info_provider,
    void *target_info_context)
{
    if (app == NULL) return;

    app->version_major = version_major;
    app->version_minor = version_minor;
    app->version_build = version_build;
    app->target_info_provider = target_info_provider;
    app->target_info_context = target_info_context;
}

static USB_CommandStatus_t USB_CommandApp_Info(
    const USB_CommandApp_t *app,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (response_capacity < USB_COMMAND_APP_INFO_DATA_SIZE)
        return USB_COMMAND_STATUS_INTERNAL_ERROR;

    response[0] = 'P';
    response[1] = 'M';
    response[2] = '0';
    response[3] = '1';
    response[4] = USB_COMMAND_PROTOCOL_VERSION;
    USB_CommandApp_WriteU32(&response[5], app->version_major);
    USB_CommandApp_WriteU32(&response[9], app->version_minor);
    USB_CommandApp_WriteU32(&response[13], app->version_build);
    *response_length = USB_COMMAND_APP_INFO_DATA_SIZE;
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_TargetInfo(
    const USB_CommandApp_t *app,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    USB_CommandTargetInfo_t info;
    USB_CommandStatus_t status;
    uint8_t *out = response;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (app->target_info_provider == NULL)
        return USB_COMMAND_STATUS_NOT_READY;
    if (response_capacity < USB_COMMAND_APP_TARGET_INFO_SIZE)
        return USB_COMMAND_STATUS_INTERNAL_ERROR;

    (void)memset(&info, 0, sizeof(info));
    status = app->target_info_provider(app->target_info_context, &info);
    if (status != USB_COMMAND_STATUS_OK) return status;

    USB_CommandApp_WriteU16(&out[0], info.vendor_id);
    USB_CommandApp_WriteU16(&out[2], info.family_id);
    USB_CommandApp_WriteU16(&out[4], info.algorithm_id);
    USB_CommandApp_WriteU32(&out[6], info.runtime.dp_idcode);
    USB_CommandApp_WriteU32(&out[10], info.runtime.cpuid);
    USB_CommandApp_WriteU32(&out[14], info.runtime.dbg_idcode);
    USB_CommandApp_WriteU32(&out[18], info.runtime.device_id);
    USB_CommandApp_WriteU32(&out[22], info.runtime.revision_id);
    USB_CommandApp_WriteU32(&out[26], info.runtime.flash_size_bytes);
    USB_CommandApp_WriteU32(&out[30], info.runtime.sram_start_address);
    USB_CommandApp_WriteU32(&out[34], info.runtime.sram_size_bytes);
    *response_length = USB_COMMAND_APP_TARGET_INFO_SIZE;
    return USB_COMMAND_STATUS_OK;
}

USB_CommandStatus_t USB_CommandApp_Dispatch(
    void *context,
    uint8_t opcode,
    const uint8_t *request,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    USB_CommandApp_t *app = (USB_CommandApp_t *)context;

    if (response_length != NULL) *response_length = 0U;
    if ((app == NULL) || (response == NULL) || (response_length == NULL) ||
        ((request == NULL) && (request_length != 0U)))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    switch (opcode)
    {
        case USB_COMMAND_INFO:
            return USB_CommandApp_Info(app, request_length, response,
                                       response_capacity, response_length);

        case USB_COMMAND_TARGET_INFO:
            return USB_CommandApp_TargetInfo(app, request_length, response,
                                              response_capacity, response_length);

        default:
            return USB_COMMAND_STATUS_INVALID_COMMAND;
    }
}
