#ifndef USB_DEVICE_APP_H
#define USB_DEVICE_APP_H

#include "../core/usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

USB_Status_t USB_DeviceApp_Init(void);
void USB_DeviceApp_Poll(void);

#ifdef __cplusplus
}
#endif
#endif /* USB_DEVICE_APP_H */
