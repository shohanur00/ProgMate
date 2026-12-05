/**
 * @file usb_device_app.c
 * @brief ProgMate USB CDC device composition for the STM32G431 board.
 */
#include "usb_device_app.h"

#include <string.h>

#include "core/usb_core.h"
#include "class/cdc/cdc_acm.h"
#include "class/cdc/cdc_descriptors.h"
#include "hal/stm32g4/usb_g431_fs.h"
#include "app/usb_command_app.h"
#include "app/usb_command_cdc.h"
#include "version_config.h"
#include "logger/frontend/logger.h"

/*
 * Temporary USB test identity only. VID 0xFFFF is reserved and MUST be
 * replaced by a legitimately assigned VID/PID before product distribution.
 * CDC interface class descriptors allow host enumeration during bench tests.
 */
#ifndef PROGMATE_USB_VID
#define PROGMATE_USB_VID 0xFFFFU
#endif
#ifndef PROGMATE_USB_PID
#define PROGMATE_USB_PID 0x0001U
#endif

static USB_Device_t g_usb_device;
static CDC_ACM_t g_usb_cdc;
static USB_CommandApp_t g_usb_command_app;
static USB_CommandCdc_t g_usb_command_bridge;

static const CDC_DescriptorIdentity_t g_usb_identity =
{
    (uint16_t)PROGMATE_USB_VID,
    (uint16_t)PROGMATE_USB_PID,
    0x0100U,
    "ProgMate",
    "ProgMate PM-01 USB CDC",
    "PM01-0001"
};

USB_Status_t USB_DeviceApp_Init(void)
{
    USB_DeviceConfig_t config;
    USB_Status_t status;

    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: initialization START");

    (void)memset(&config, 0, sizeof(config));
    CDC_ACM_ContextInit(&g_usb_cdc);

    config.hal = USB_G431_FS_GetDriver();
    config.hal_context = &g_usb_device;
    config.class_driver = CDC_ACM_GetClassDriver();
    config.class_context = &g_usb_cdc;
    config.get_descriptor = CDC_Descriptors_Get;
    config.configuration_count = 1U;
    config.descriptor_context = (void *)&g_usb_identity;
    config.setup_request = CDC_ACM_SetupRequest;
    config.setup_context = &g_usb_cdc;
    config.control_in_prepare = CDC_ACM_ControlInPrepare;
    config.control_in_context = &g_usb_cdc;
    config.control_out_prepare = CDC_ACM_ControlOutPrepare;
    config.control_out_complete = CDC_ACM_ControlOutComplete;
    config.control_out_context = &g_usb_cdc;
    config.set_configuration = CDC_ACM_SetConfiguration;
    config.configuration_context = &g_usb_cdc;

    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: calling USB_Core_Init");
    status = USB_Core_Init(&g_usb_device, &config);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: USB_Core_Init status=%u",
             (unsigned int)status);
    if (status != USB_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB APP: core initialization FAILED status=%u",
                  (unsigned int)status);
        return status;
    }

    CDC_ACM_BindDevice(&g_usb_cdc, &g_usb_device);

    USB_CommandApp_Init(&g_usb_command_app,
        FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_BUILD,
        NULL, NULL);
    USB_CommandCdc_Init(&g_usb_command_bridge, &g_usb_cdc,
        USB_CommandApp_Dispatch, &g_usb_command_app);

    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: calling USB_Core_Start");
    status = USB_Core_Start(&g_usb_device);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: USB_Core_Start status=%u",
             (unsigned int)status);
    if (status != USB_STATUS_OK)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB APP: device CONNECT FAILED status=%u",
                  (unsigned int)status);
        (void)USB_Core_Stop(&g_usb_device);
        return status;
    }

    LOG_INFO(LOG_MODULE_SYSTEM, "USB APP: initialization COMPLETE");
    return USB_STATUS_OK;
}

void USB_DeviceApp_Poll(void)
{
    USB_CommandCdc_Poll(&g_usb_command_bridge);
    USB_G431_FS_DebugPoll();
}
