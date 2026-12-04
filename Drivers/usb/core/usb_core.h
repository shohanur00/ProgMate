/* Top-level USB core API. */
#ifndef USB_CORE_H
#define USB_CORE_H
#include "usb_device.h"
USB_Status_t USB_Core_Init(USB_Device_t *device,const USB_DeviceConfig_t *config);
USB_Status_t USB_Core_Start(USB_Device_t *device);
void USB_Core_Stop(USB_Device_t *device);
USB_Status_t USB_Core_OnEvent(USB_Device_t *device,const USB_Event_t *event);
void USB_Core_IRQHandler(USB_Device_t *device);
#endif
