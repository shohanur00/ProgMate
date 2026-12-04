/**
 * @file usb_device.h
 * @brief USB device instance and lifecycle API.
 *
 * The device object binds one hardware backend and one optional USB class
 * driver. Protocol handling remains in the portable USB core.
 */
#ifndef USB_DEVICE_H
#define USB_DEVICE_H

#include "usb_types.h"
#include "usb_endpoint.h"
#include "../hal/usb_hal.h"
#include "../class/usb_class.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    const USB_HAL_Driver_t *hal;
    void *hal_context;

    const USB_ClassDriver_t *class_driver;
    void *class_context;

} USB_DeviceConfig_t;

struct USB_Device
{
    USB_DeviceConfig_t config;

    USB_DeviceState_t state;
    USB_DeviceState_t state_before_suspend;
    USB_Speed_t speed;

    USB_Endpoint_t endpoints[USB_DEVICE_MAX_ENDPOINTS];

    uint8_t initialized;
    uint8_t started;
};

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
