/**
 * @file usb_hal.h
 * @brief MCU-independent USB peripheral abstraction.
 *
 * Each USB controller backend implements this interface. Backend source
 * files may include CMSIS or vendor register headers; the portable core
 * must not depend on them.
 */
#ifndef USB_HAL_H
#define USB_HAL_H

#include "../core/usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    USB_Status_t (*init)(void *context);
    void (*deinit)(void *context);
    USB_Status_t (*connect)(void *context);
    void (*disconnect)(void *context);

    /* USB address takes effect after the control status stage. */
    USB_Status_t (*set_address)(void *context, uint8_t address);

    USB_Status_t (*endpoint_open)(void *context,
                                  uint8_t endpoint_address,
                                  USB_EndpointType_t type,
                                  uint16_t max_packet_size,
                                  uint8_t interval);
    /*
     * Close an endpoint and release its controller resources. This operation
     * must be retry-safe: return OK if the endpoint is already closed (for
     * example, because a bus reset cleared its hardware state). If an attempt
     * returns an error, a later call must be able to complete the close.
     */
    USB_Status_t (*endpoint_close)(void *context,
                                   uint8_t endpoint_address);
    /*
     * Submit one logical endpoint transfer. The backend is responsible for
     * splitting it into max-packet-size transactions and must report exactly
     * one DATA_IN/DATA_OUT completion event after the entire submitted
     * transfer has completed (not once per USB packet). A zero length is a
     * valid ZLP/status-stage submission. For an OUT transfer, the backend
     * writes received bytes into the supplied buffer and reports one
     * DATA_OUT event with data_length equal to the actual received byte
     * count (which may be shorter than the requested length on a short
     * packet). The buffer remains owned by the caller.
     */
    USB_Status_t (*transfer_submit)(void *context,
                                    uint8_t endpoint_address,
                                    uint8_t *buffer,
                                    uint16_t length);
    USB_Status_t (*endpoint_stall)(void *context,
                                   uint8_t endpoint_address);
    USB_Status_t (*endpoint_clear_stall)(void *context,
                                         uint8_t endpoint_address);

    /*
     * Backend acknowledges IRQ flags, decodes setup packets and reports
     * normalized events through USB_Core_OnEvent().
     */
    void (*irq_handler)(void *context);

    /*
     * Required cancellation hook. It must stop any in-flight transfer for
     * the endpoint, return OK when no transfer is active, and suppress any
     * later completion event for the cancelled transfer. The core uses it
     * to abort superseded EP0 transactions and recover from errors.
     */
    USB_Status_t (*transfer_cancel)(void *context,
                                    uint8_t endpoint_address);

} USB_HAL_Driver_t;

#ifdef __cplusplus
}
#endif

#endif /* USB_HAL_H */
