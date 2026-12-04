/**
 * @file usb_control.h
 * @brief USB endpoint-zero control transfer engine.
 */
#ifndef USB_CONTROL_H
#define USB_CONTROL_H

#include "usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct USB_Device;
typedef struct USB_Device USB_Device_t;

USB_Status_t USB_Control_Init(USB_Device_t *device);
USB_Status_t USB_Control_Deinit(USB_Device_t *device);
USB_Status_t USB_Control_OnEvent(USB_Device_t *device,
                                 const USB_Event_t *event);

#ifdef __cplusplus
}
#endif

#endif /* USB_CONTROL_H */
