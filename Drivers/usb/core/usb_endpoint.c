/**
 * @file usb_endpoint.c
 * @brief Endpoint state management and HAL dispatch.
 */

#include "usb_endpoint.h"
#include "usb_device.h"

#include <stddef.h>

static USB_Endpoint_t *USB_EP_Find(USB_Device_t *device,
                                  uint8_t endpoint_address)
{
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        if ((device->endpoints[i].is_open != 0U) &&
            (device->endpoints[i].address == endpoint_address))
        {
            return &device->endpoints[i];
        }
    }

    return NULL;
}

static USB_Endpoint_t *USB_EP_FindFree(USB_Device_t *device)
{
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        if (device->endpoints[i].is_open == 0U)
        {
            return &device->endpoints[i];
        }
    }

    return NULL;
}

USB_Status_t USB_Endpoint_Open(USB_Device_t *device,
                               uint8_t endpoint_address,
                               USB_EndpointType_t type,
                               uint16_t max_packet_size,
                               uint8_t interval)
{
    if ((device == NULL) || (device->initialized == 0U) ||
        (max_packet_size == 0U) ||
        ((endpoint_address & 0x70U) != 0U) ||
        ((uint32_t)type > (uint32_t)USB_ENDPOINT_INTERRUPT) ||
        ((((endpoint_address & 0x0FU) == 0U) &&
          (type != USB_ENDPOINT_CONTROL)) ||
         (((endpoint_address & 0x0FU) != 0U) &&
          (type == USB_ENDPOINT_CONTROL))))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    /*
     * During reset recovery the controller's non-control endpoint state is
     * not stable. EP0 must remain openable here because USB_Control_Init()
     * rebuilds the control endpoint pair before recovery is completed.
     */
    if ((device->bus_reset_pending != 0U) &&
        ((endpoint_address & 0x0FU) != 0U))
    {
        return USB_STATUS_BUSY;
    }

    /* Do not allocate new hardware resources during device teardown. */
    if (device->stop_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    if (USB_EP_Find(device, endpoint_address) != NULL)
    {
        return USB_STATUS_BUSY;
    }

    USB_Endpoint_t *endpoint = USB_EP_FindFree(device);

    if (endpoint == NULL)
    {
        return USB_STATUS_NO_MEMORY;
    }

    USB_Status_t status = device->config.hal->endpoint_open(
        device->config.hal_context,
        endpoint_address,
        type,
        max_packet_size,
        interval);

    if (status != USB_STATUS_OK)
    {
        return status;
    }

    endpoint->address = endpoint_address;
    endpoint->type = type;
    endpoint->max_packet_size = max_packet_size;
    endpoint->interval = interval;
    endpoint->is_open = 1U;

    return USB_STATUS_OK;
}

USB_Status_t USB_Endpoint_Close(USB_Device_t *device,
                                uint8_t endpoint_address)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);

    if (endpoint == NULL)
    {
        return USB_STATUS_INVALID_PARAM;
    }

    /*
     * Enter closing state before cancellation. If cancellation fails, the
     * endpoint and its transfer buffers remain owned by the HAL, so reject
     * new operations while preserving the endpoint record for a safe retry.
     */
    endpoint->closing = 1U;

    USB_Status_t status = device->config.hal->transfer_cancel(
        device->config.hal_context, endpoint_address);
    if (status != USB_STATUS_OK)
    {
        return status;
    }

    /* Cancellation succeeded; the hardware endpoint can now be released. */
    status = device->config.hal->endpoint_close(
        device->config.hal_context, endpoint_address);

    if (status == USB_STATUS_OK)
    {
        endpoint->is_open = 0U;
        endpoint->halted = 0U;
        endpoint->closing = 0U;
    }

    return status;
}

USB_Status_t USB_Endpoint_Transfer(USB_Device_t *device,
                                   uint8_t endpoint_address,
                                   uint8_t *buffer,
                                   uint16_t length)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    if ((buffer == NULL) && (length != 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    if (device->stop_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    /*
     * A physical bus reset invalidates the controller's endpoint state.
     * Until reset recovery has cancelled old transfers and rebuilt EP0,
     * reject new submissions against the retained software endpoint table.
     */
    if (device->bus_reset_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);

    if (endpoint == NULL)
    {
        return USB_STATUS_INVALID_PARAM;
    }

    /*
     * A suspended bus cannot make forward progress, and a halted endpoint
     * must remain quiescent until CLEAR_FEATURE successfully clears the halt.
     */
    if ((device->state == USB_DEVICE_STATE_SUSPENDED) ||
        (endpoint->halted != 0U) ||
        (endpoint->closing != 0U))
    {
        return USB_STATUS_BUSY;
    }

    return device->config.hal->transfer_submit(
        device->config.hal_context,
        endpoint_address,
        buffer,
        length);
}

USB_Status_t USB_Endpoint_Stall(USB_Device_t *device,
                                uint8_t endpoint_address)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    if (device->stop_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);
    if (endpoint == NULL)
    {
        return USB_STATUS_INVALID_PARAM;
    }
    if (endpoint->closing != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Status_t status = device->config.hal->endpoint_stall(
        device->config.hal_context, endpoint_address);

    if (status == USB_STATUS_OK)
    {
        USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);
        endpoint->halted = 1U;
    }

    return status;
}

USB_Status_t USB_Endpoint_ClearStall(USB_Device_t *device,
                                     uint8_t endpoint_address)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    if (device->stop_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);
    if (endpoint == NULL)
    {
        return USB_STATUS_INVALID_PARAM;
    }
    if (endpoint->closing != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Status_t status = device->config.hal->endpoint_clear_stall(
        device->config.hal_context, endpoint_address);

    if (status == USB_STATUS_OK)
    {
        USB_Endpoint_t *endpoint = USB_EP_Find(device, endpoint_address);
        endpoint->halted = 0U;
    }

    return status;
}
