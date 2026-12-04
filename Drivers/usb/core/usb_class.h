/**
 * @file usb_class.h
 * @brief Interface implemented by USB device classes (CDC, HID, MSC, etc.).
 */

#ifndef USB_CLASS_H
#define USB_CLASS_H

#include "usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    USB_Status_t (*init)(void *context);
    void (*deinit)(void *context);

    /*
     * Receives decoded USB events from the core. SETUP events are delivered
     * here until the standard request/EP0 engine is implemented.
     */
    USB_Status_t (*on_event)(void *context, const USB_Event_t *event);

} USB_ClassDriver_t;

#ifdef __cplusplus
}
#endif

#endif /* USB_CLASS_H */
