/**
 * @file usb_class.h
 * @brief Common interface for USB device classes.
 *
 * CDC, HID, MSC and future class drivers implement this interface.
 */
#ifndef USB_CLASS_H
#define USB_CLASS_H

#include "../core/usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    USB_Status_t (*init)(void *context);
    void (*deinit)(void *context);
    USB_Status_t (*on_event)(void *context, const USB_Event_t *event);

} USB_ClassDriver_t;

#ifdef __cplusplus
}
#endif

#endif /* USB_CLASS_H */
