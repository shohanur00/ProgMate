/* Common interface for USB device classes. */
#ifndef USB_CLASS_H
#define USB_CLASS_H
#include "../core/usb_types.h"
typedef struct { USB_Status_t (*init)(void *context); void (*deinit)(void *context); USB_Status_t (*on_event)(void *context,const USB_Event_t *event); } USB_ClassDriver_t;
#endif
