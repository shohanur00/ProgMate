/**
 * @file usb_core.c
 * @brief USB core entry points and interrupt dispatch.
 */

#include "usb_core.h"
#include "cdefs/cdefs.h"

USB_Status_t USB_Core_Init(USB_Device_t *device,
                           const USB_DeviceConfig_t *config)
{
    return USB_Device_Init(device, config);
}

USB_Status_t USB_Core_Start(USB_Device_t *device)
{
    return USB_Device_Start(device);
}

void USB_Core_Stop(USB_Device_t *device)
{
    USB_Device_Stop(device);
}

USB_Status_t USB_Core_OnEvent(USB_Device_t *device,
                              const USB_Event_t *event)
{
    return USB_Device_OnEvent(device, event);
}

void USB_Core_IRQHandler(USB_Device_t *device)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return;
    }

    device->config.hal->irq_handler(device->config.hal_context);
}
