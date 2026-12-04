/* USB HAL interface */
#ifndef USB_HAL_H
#define USB_HAL_H
#include "../core/usb_types.h"
typedef struct {
 USB_Status_t (*init)(void *context);
 void (*deinit)(void *context);
 USB_Status_t (*connect)(void *context);
 void (*disconnect)(void *context);
 USB_Status_t (*endpoint_open)(void *context,uint8_t address,USB_EndpointType_t type,uint16_t max_packet_size,uint8_t interval);
 USB_Status_t (*endpoint_close)(void *context,uint8_t address);
 USB_Status_t (*transfer_submit)(void *context,uint8_t address,uint8_t *buffer,uint16_t length);
 USB_Status_t (*endpoint_stall)(void *context,uint8_t address);
 USB_Status_t (*endpoint_clear_stall)(void *context,uint8_t address);
 void (*irq_handler)(void *context);
} USB_HAL_Driver_t;
#endif
