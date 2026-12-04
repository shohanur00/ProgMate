/**
 * @file usb_endpoint.h
 * @brief USB endpoint state and endpoint management API.
 */
#ifndef USB_ENDPOINT_H
#define USB_ENDPOINT_H

#include "usb_types.h"
#include "../config/usb_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct USB_Device USB_Device_t;

typedef struct
{
    uint8_t address;
    uint8_t is_open;
    uint8_t halted;
    uint8_t closing;
    USB_EndpointType_t type;
    uint16_t max_packet_size;
    uint8_t interval;

} USB_Endpoint_t;

USB_Status_t USB_Endpoint_Open(USB_Device_t *device,
                               uint8_t endpoint_address,
                               USB_EndpointType_t type,
                               uint16_t max_packet_size,
                               uint8_t interval);

USB_Status_t USB_Endpoint_Close(USB_Device_t *device,
                                uint8_t endpoint_address);

USB_Status_t USB_Endpoint_Transfer(USB_Device_t *device,
                                   uint8_t endpoint_address,
                                   uint8_t *buffer,
                                   uint16_t length);

USB_Status_t USB_Endpoint_Stall(USB_Device_t *device,
                                uint8_t endpoint_address);

USB_Status_t USB_Endpoint_ClearStall(USB_Device_t *device,
                                     uint8_t endpoint_address);

#ifdef __cplusplus
}
#endif

#endif /* USB_ENDPOINT_H */
