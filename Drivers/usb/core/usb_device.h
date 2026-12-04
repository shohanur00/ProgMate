/**
 * @file usb_device.h
 * @brief Public API for the MCU-independent USB device core.
 *
 * The core owns device lifecycle and class-event routing. USB controller
 * register access is delegated to USB_ControllerOps_t.
 */

#ifndef USB_DEVICE_H
#define USB_DEVICE_H

#include "usb_controller.h"
#include "usb_class.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    const USB_ControllerOps_t *controller;
    void *controller_context;

    const USB_ClassDriver_t *class_driver;
    void *class_context;
} USB_DeviceConfig_t;

typedef struct
{
    USB_DeviceConfig_t config;
    USB_DeviceState_t state;
    USB_DeviceState_t state_before_suspend;
    USB_Speed_t speed;
    uint8_t initialized;
    uint8_t started;
} USB_Device_t;

USB_Status_t USB_Device_Init(USB_Device_t *device,
                             const USB_DeviceConfig_t *config);

USB_Status_t USB_Device_Start(USB_Device_t *device);

void USB_Device_Stop(USB_Device_t *device);

USB_Status_t USB_Device_OnEvent(USB_Device_t *device,
                                const USB_Event_t *event);

USB_DeviceState_t USB_Device_GetState(const USB_Device_t *device);

USB_Speed_t USB_Device_GetSpeed(const USB_Device_t *device);

#ifdef __cplusplus
}
#endif

#endif /* USB_DEVICE_H */
