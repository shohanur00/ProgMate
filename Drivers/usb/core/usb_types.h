/**
 * @file usb_types.h
 * @brief MCU-independent USB device types.
 *
 * This header contains protocol-level types only. It must not include
 * CMSIS, vendor HAL headers, or MCU register definitions.
 */

#ifndef USB_TYPES_H
#define USB_TYPES_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    USB_STATUS_OK = 0,
    USB_STATUS_ERROR,
    USB_STATUS_INVALID_PARAM,
    USB_STATUS_NOT_INITIALIZED,
    USB_STATUS_BUSY,
    USB_STATUS_UNSUPPORTED,
    USB_STATUS_NO_MEMORY,
    USB_STATUS_TIMEOUT
} USB_Status_t;

typedef enum
{
    USB_SPEED_UNKNOWN = 0,
    USB_SPEED_LOW,
    USB_SPEED_FULL,
    USB_SPEED_HIGH
} USB_Speed_t;

typedef enum
{
    USB_DEVICE_STATE_DETACHED = 0,
    USB_DEVICE_STATE_ATTACHED,
    USB_DEVICE_STATE_DEFAULT,
    USB_DEVICE_STATE_ADDRESSED,
    USB_DEVICE_STATE_CONFIGURED,
    USB_DEVICE_STATE_SUSPENDED
} USB_DeviceState_t;

typedef enum
{
    USB_ENDPOINT_CONTROL = 0,
    USB_ENDPOINT_ISOCHRONOUS,
    USB_ENDPOINT_BULK,
    USB_ENDPOINT_INTERRUPT
} USB_EndpointType_t;

typedef enum
{
    USB_EVENT_BUS_RESET = 0,
    USB_EVENT_SETUP,
    USB_EVENT_DATA_OUT,
    USB_EVENT_DATA_IN,
    USB_EVENT_SUSPEND,
    USB_EVENT_RESUME,
    USB_EVENT_SOF,
    USB_EVENT_ERROR
} USB_EventType_t;

/*
 * USB setup packet fields are stored in host byte order.
 * The controller backend is responsible for decoding the eight
 * wire-format bytes before forwarding USB_EVENT_SETUP.
 */
typedef struct
{
    uint8_t  bmRequestType;
    uint8_t  bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} USB_SetupPacket_t;

/*
 * DATA_IN and DATA_OUT are logical transfer-completion events. A controller
 * backend may service multiple USB packets for one submitted transfer, but
 * must emit one event only after that full transfer is complete.
 */
typedef struct
{
    USB_EventType_t type;
    uint8_t endpoint_address;
    uint16_t data_length;
    const uint8_t *data;
    USB_SetupPacket_t setup;
    USB_Speed_t speed;
    USB_Status_t error;
} USB_Event_t;

#ifdef __cplusplus
}
#endif

#endif /* USB_TYPES_H */
