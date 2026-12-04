/**
 * @file usb_controller.h
 * @brief Hardware controller contract for the portable USB device core.
 *
 * Each MCU/controller family supplies an implementation of this interface.
 * Implementations may use CMSIS or vendor register definitions internally;
 * this interface must remain MCU-independent.
 */

#ifndef USB_CONTROLLER_H
#define USB_CONTROLLER_H

#include "usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    USB_Status_t (*init)(void *context);
    void (*deinit)(void *context);
    USB_Status_t (*connect)(void *context);
    void (*disconnect)(void *context);

    USB_Status_t (*endpoint_open)(void *context,
                                  uint8_t endpoint_address,
                                  USB_EndpointType_t type,
                                  uint16_t max_packet_size,
                                  uint8_t interval);

    USB_Status_t (*endpoint_close)(void *context,
                                   uint8_t endpoint_address);

    USB_Status_t (*transfer_submit)(void *context,
                                    uint8_t endpoint_address,
                                    uint8_t *buffer,
                                    uint16_t length);

    USB_Status_t (*endpoint_stall)(void *context,
                                   uint8_t endpoint_address);

    USB_Status_t (*endpoint_clear_stall)(void *context,
                                         uint8_t endpoint_address);

    /*
     * Called by the USB peripheral interrupt handler. The backend must
     * translate hardware flags/FIFO activity into USB_Event_t events and
     * forward them to USB_Device_OnEvent().
     */
    void (*irq_handler)(void *context);

} USB_ControllerOps_t;

#ifdef __cplusplus
}
#endif

#endif /* USB_CONTROLLER_H */
