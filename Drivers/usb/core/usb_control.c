/**
 * @file usb_control.c
 * @brief USB EP0 setup, data and status stage handling.
 *
 * Descriptor storage and class/vendor request handling are supplied by
 * application callbacks. The hardware backend owns packet-level transfers.
 */
#include "usb_control.h"
#include "usb_device.h"
#include "usb_endpoint.h"

#include <stddef.h>
#include <string.h>

#define USB_REQ_GET_STATUS          0x00U
#define USB_REQ_CLEAR_FEATURE       0x01U
#define USB_REQ_SET_FEATURE         0x03U
#define USB_REQ_SET_ADDRESS         0x05U
#define USB_REQ_GET_DESCRIPTOR      0x06U
#define USB_REQ_GET_CONFIGURATION   0x08U
#define USB_REQ_SET_CONFIGURATION   0x09U

#define USB_REQ_TYPE_MASK           0x60U
#define USB_REQ_TYPE_STANDARD       0x00U
#define USB_REQ_RECIPIENT_MASK      0x1FU
#define USB_REQ_RECIPIENT_DEVICE    0x00U
#define USB_REQ_RECIPIENT_INTERFACE 0x01U
#define USB_REQ_RECIPIENT_ENDPOINT  0x02U
#define USB_REQ_DIR_IN              0x80U
#define USB_FEATURE_ENDPOINT_HALT   0x00U
#define USB_EP0_OUT                  0x00U
#define USB_EP0_IN                   0x80U
#define USB_EP0_MAX_PACKET_SIZE      64U

typedef enum
{
    USB_CONTROL_STAGE_IDLE = 0,
    USB_CONTROL_STAGE_DATA_IN,
    USB_CONTROL_STAGE_DATA_IN_ZLP,
    USB_CONTROL_STAGE_DATA_OUT,
    USB_CONTROL_STAGE_STATUS_IN,
    USB_CONTROL_STAGE_STATUS_OUT,
    USB_CONTROL_STAGE_DEFERRED_ADDRESS,
    USB_CONTROL_STAGE_DEFERRED_CONFIGURATION
} USB_ControlStage_t;

static uint8_t USB_Control_IsConfigured(const USB_Device_t *device)
{
    return (device->state == USB_DEVICE_STATE_CONFIGURED) ? 1U : 0U;
}

static uint8_t USB_Control_IsValidEndpointAddress(uint8_t address)
{
    return ((address & 0x70U) == 0U) ? 1U : 0U;
}

/*
 * Resolve bConfigurationValue from the actual configuration descriptors.
 * The descriptor index is an ordinal; bConfigurationValue is an independent
 * USB-defined value and must not be inferred from that index.
 */
static USB_Status_t USB_Control_IsConfigurationSupported(
    USB_Device_t *device, uint8_t configuration)
{
    uint8_t index;
    uint8_t found = 0U;
    uint8_t seen_values[USB_DEVICE_MAX_CONFIGURATIONS] = {0U};

    if (configuration == 0U)
    {
        return USB_STATUS_OK;
    }

    if ((device->config.configuration_count == 0U) ||
        (device->config.get_descriptor == NULL))
    {
        return USB_STATUS_UNSUPPORTED;
    }

    for (index = 0U; index < device->config.configuration_count; index++)
    {
        const uint8_t *descriptor = NULL;
        uint16_t descriptor_length = 0U;
        uint16_t total_length;
        uint8_t value;

        if (device->config.get_descriptor(
                device->config.descriptor_context, 2U, index, 0U,
                &descriptor, &descriptor_length) != USB_STATUS_OK)
        {
            return USB_STATUS_ERROR;
        }

        if ((descriptor == NULL) || (descriptor_length < 9U) ||
            (descriptor[0] < 9U) || (descriptor[1] != 2U))
        {
            return USB_STATUS_ERROR;
        }

        total_length = (uint16_t)descriptor[2] |
                       ((uint16_t)descriptor[3] << 8U);
        if ((total_length < descriptor[0]) ||
            (total_length > descriptor_length))
        {
            return USB_STATUS_ERROR;
        }

        value = descriptor[5];
        if (value == 0U)
        {
            return USB_STATUS_ERROR;
        }

        /*
         * bConfigurationValue must be unique across the complete descriptor
         * set, not merely unique for the value requested by the host.
         */
        {
            uint8_t previous;
            for (previous = 0U; previous < index; previous++)
            {
                if (seen_values[previous] == value)
                {
                    return USB_STATUS_ERROR;
                }
            }
        }
        seen_values[index] = value;

        if (value == configuration)
        {
            found = 1U;
        }
    }

    return (found != 0U) ? USB_STATUS_OK : USB_STATUS_UNSUPPORTED;
}

/* Close every non-control endpoint when the device is unconfigured. */
static USB_Status_t USB_Control_CloseNonControlEndpoints(
    USB_Device_t *device)
{
    USB_Status_t result = USB_STATUS_OK;
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        uint8_t address;

        if ((device->endpoints[i].is_open == 0U) ||
            ((device->endpoints[i].address & 0x0FU) == 0U))
        {
            continue;
        }

        address = device->endpoints[i].address;
        if (USB_Endpoint_Close(device, address) != USB_STATUS_OK)
        {
            /* Continue closing other endpoints; report failure after cleanup. */
            result = USB_STATUS_ERROR;
        }
    }

    return result;
}

static void USB_Control_ClearPendingOut(USB_Device_t *device)
{
    if (device->control_out_buffer != NULL)
    {
        if (device->config.control_out_cancel != NULL)
        {
            device->config.control_out_cancel(
                device->config.control_out_context,
                &device->control_setup);
        }
    }

    device->control_out_buffer = NULL;
    device->control_out_capacity = 0U;
}

static USB_Status_t USB_Control_CancelEndpoint(USB_Device_t *device,
                                               uint8_t endpoint_address)
{
    return device->config.hal->transfer_cancel(
        device->config.hal_context, endpoint_address);
}

static USB_Status_t USB_Control_Abort(USB_Device_t *device,
                                      uint8_t stall_endpoints)
{
    USB_Status_t out_status;
    USB_Status_t in_status;

    /*
     * Stop the hardware OUT transfer before releasing its application-owned
     * buffer. The cancellation callback may make that buffer available for
     * reuse, so it must never run while the controller can still write to it.
     */
    out_status = USB_Control_CancelEndpoint(device, USB_EP0_OUT);
    in_status = USB_Control_CancelEndpoint(device, USB_EP0_IN);

    if (out_status == USB_STATUS_OK)
    {
        USB_Control_ClearPendingOut(device);
    }

    /*
     * Do not discard the control transaction while either direction may
     * still be active. A later SETUP/reset can retry cancellation safely.
     */
    if ((out_status != USB_STATUS_OK) || (in_status != USB_STATUS_OK))
    {
        return USB_STATUS_ERROR;
    }

    if ((device->control_stage ==
         USB_CONTROL_STAGE_DEFERRED_CONFIGURATION) &&
        (device->config.set_configuration != NULL))
    {
        /*
         * Configuration resources were prepared before the status stage.
         * If a new SETUP/reset aborts that request, restore the active
         * configuration before discarding the pending value. Preserve the
         * transaction if rollback fails so a later abort can retry it.
         */
        if (device->config.set_configuration(
                device->config.configuration_context,
                device->control_configuration) != USB_STATUS_OK)
        {
            return USB_STATUS_ERROR;
        }
    }

    device->control_stage = USB_CONTROL_STAGE_IDLE;
    device->control_transfer_length = 0U;
    device->control_zlp_pending = 0U;
    device->control_pending_address = 0U;
    device->control_pending_configuration = 0U;

    if (stall_endpoints != 0U)
    {
        USB_Status_t out_stall = USB_Endpoint_Stall(device, USB_EP0_OUT);
        USB_Status_t in_stall = USB_Endpoint_Stall(device, USB_EP0_IN);

        if ((out_stall != USB_STATUS_OK) || (in_stall != USB_STATUS_OK))
        {
            return USB_STATUS_ERROR;
        }
    }

    return USB_STATUS_OK;
}

USB_Status_t USB_Control_Deinit(USB_Device_t *device)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    return USB_Control_Abort(device, 0U);
}

static USB_Status_t USB_Control_Stall(USB_Device_t *device)
{
    if (USB_Control_Abort(device, 1U) != USB_STATUS_OK)
    {
        return USB_STATUS_ERROR;
    }
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_Control_StatusIn(USB_Device_t *device,
                                         USB_ControlStage_t next_stage)
{
    device->control_stage = next_stage;
    return USB_Endpoint_Transfer(device, USB_EP0_IN, NULL, 0U);
}

static USB_Status_t USB_Control_Send(USB_Device_t *device,
                                     const uint8_t *data,
                                     uint16_t length)
{
    if ((data == NULL) && (length != 0U))
    {
        return USB_Control_Stall(device);
    }

    if (length > device->control_setup.wLength)
    {
        length = device->control_setup.wLength;
    }

    device->control_transfer_length = length;
    device->control_zlp_pending =
        ((length < device->control_setup.wLength) &&
         ((length % USB_EP0_MAX_PACKET_SIZE) == 0U)) ? 1U : 0U;
    device->control_stage = USB_CONTROL_STAGE_DATA_IN;
    return USB_Endpoint_Transfer(device, USB_EP0_IN,
                                 (uint8_t *)data, length);
}

static USB_Status_t USB_Control_GetStatus(USB_Device_t *device)
{
    uint8_t recipient =
        (uint8_t)(device->control_setup.bmRequestType &
                  USB_REQ_RECIPIENT_MASK);
    uint16_t status = 0U;

    if ((device->control_setup.wValue != 0U) ||
        (device->control_setup.wLength != 2U) ||
        (device->control_setup.bmRequestType !=
         (uint8_t)(USB_REQ_DIR_IN | recipient)))
    {
        return USB_Control_Stall(device);
    }

    if (recipient == USB_REQ_RECIPIENT_DEVICE)
    {
        if (device->control_setup.wIndex != 0U)
        {
            return USB_Control_Stall(device);
        }

        status = device->self_powered ? 1U : 0U;
        status |= device->remote_wakeup_enabled ? 2U : 0U;
    }
    else if (recipient == USB_REQ_RECIPIENT_INTERFACE)
    {
        if ((USB_Control_IsConfigured(device) == 0U) ||
            ((device->control_setup.wIndex & 0xFF00U) != 0U))
        {
            return USB_Control_Stall(device);
        }
    }
    else if (recipient == USB_REQ_RECIPIENT_ENDPOINT)
    {
        uint8_t ep = (uint8_t)device->control_setup.wIndex;
        uint32_t i;

        if (((device->control_setup.wIndex & 0xFF00U) != 0U) ||
            (USB_Control_IsValidEndpointAddress(ep) == 0U) ||
            (((ep & 0x0FU) != 0U) &&
             (USB_Control_IsConfigured(device) == 0U)))
        {
            return USB_Control_Stall(device);
        }

        for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
        {
            if ((device->endpoints[i].is_open != 0U) &&
                (device->endpoints[i].address == ep))
            {
                status = device->endpoints[i].halted ? 1U : 0U;
                break;
            }
        }

        if (i == USB_DEVICE_MAX_ENDPOINTS)
        {
            return USB_Control_Stall(device);
        }
    }
    else
    {
        return USB_Control_Stall(device);
    }

    device->control_status_buffer[0] = (uint8_t)status;
    device->control_status_buffer[1] = (uint8_t)(status >> 8U);
    return USB_Control_Send(device, device->control_status_buffer, 2U);
}

static USB_Status_t USB_Control_HandleStandard(USB_Device_t *device)
{
    const USB_SetupPacket_t *setup = &device->control_setup;
    uint8_t recipient =
        (uint8_t)(setup->bmRequestType & USB_REQ_RECIPIENT_MASK);

    switch (setup->bRequest)
    {
        case USB_REQ_GET_DESCRIPTOR:
        {
            const uint8_t *descriptor = NULL;
            uint16_t descriptor_length = 0U;

            if (((setup->bmRequestType & USB_REQ_DIR_IN) == 0U) ||
                ((setup->bmRequestType & USB_REQ_TYPE_MASK) !=
                 USB_REQ_TYPE_STANDARD) ||
                ((recipient != USB_REQ_RECIPIENT_DEVICE) &&
                 (recipient != USB_REQ_RECIPIENT_INTERFACE)) ||
                (device->config.get_descriptor == NULL))
            {
                return USB_Control_Stall(device);
            }

            if (device->config.get_descriptor(
                    device->config.descriptor_context,
                    (uint8_t)(setup->wValue >> 8U),
                    (uint8_t)setup->wValue,
                    setup->wIndex,
                    &descriptor,
                    &descriptor_length) != USB_STATUS_OK)
            {
                return USB_Control_Stall(device);
            }

            if ((descriptor == NULL) || (descriptor_length == 0U))
            {
                return USB_Control_Stall(device);
            }

            return USB_Control_Send(device, descriptor, descriptor_length);
        }

        case USB_REQ_SET_ADDRESS:
            if ((setup->bmRequestType != 0x00U) ||
                (recipient != USB_REQ_RECIPIENT_DEVICE) ||
                ((device->state != USB_DEVICE_STATE_DEFAULT) &&
                 (device->state != USB_DEVICE_STATE_ADDRESSED)) ||
                ((setup->wValue & 0xFF80U) != 0U) ||
                (setup->wIndex != 0U) || (setup->wLength != 0U))
            {
                return USB_Control_Stall(device);
            }
            device->control_pending_address = (uint8_t)setup->wValue;
            return USB_Control_StatusIn(
                device, USB_CONTROL_STAGE_DEFERRED_ADDRESS);

        case 0x0AU: /* GET_INTERFACE: only alternate setting zero is exposed. */
            if ((setup->bmRequestType != 0x81U) ||
                (device->state != USB_DEVICE_STATE_CONFIGURED) ||
                (setup->wValue != 0U) ||
                ((setup->wIndex & 0xFF00U) != 0U) ||
                (setup->wIndex >= 2U) || (setup->wLength != 1U))
            {
                return USB_Control_Stall(device);
            }
            device->control_status_buffer[0] = 0U;
            return USB_Control_Send(device, device->control_status_buffer, 1U);

        case 0x0BU: /* SET_INTERFACE: alternate setting zero only. */
            if ((setup->bmRequestType != 0x01U) ||
                (device->state != USB_DEVICE_STATE_CONFIGURED) ||
                (setup->wValue != 0U) ||
                ((setup->wIndex & 0xFF00U) != 0U) ||
                (setup->wIndex >= 2U) || (setup->wLength != 0U))
            {
                return USB_Control_Stall(device);
            }
            return USB_Control_StatusIn(device, USB_CONTROL_STAGE_STATUS_IN);

        case USB_REQ_GET_CONFIGURATION:
            if ((setup->bmRequestType != 0x80U) ||
                (recipient != USB_REQ_RECIPIENT_DEVICE) ||
                ((device->state != USB_DEVICE_STATE_ADDRESSED) &&
                 (device->state != USB_DEVICE_STATE_CONFIGURED)) ||
                (setup->wValue != 0U) || (setup->wIndex != 0U) ||
                (setup->wLength != 1U))
            {
                return USB_Control_Stall(device);
            }
            device->control_status_buffer[0] = device->control_configuration;
            return USB_Control_Send(device, device->control_status_buffer, 1U);

        case USB_REQ_SET_CONFIGURATION:
            if ((setup->bmRequestType != 0x00U) ||
                (recipient != USB_REQ_RECIPIENT_DEVICE) ||
                (device->state != USB_DEVICE_STATE_ADDRESSED &&
                 device->state != USB_DEVICE_STATE_CONFIGURED) ||
                ((setup->wValue & 0xFF00U) != 0U) ||
                (setup->wIndex != 0U) || (setup->wLength != 0U) ||
                (setup->wValue > 0x00FFU) ||
                (USB_Control_IsConfigurationSupported(
                    device, (uint8_t)setup->wValue) != USB_STATUS_OK))
            {
                return USB_Control_Stall(device);
            }
            device->control_pending_configuration = (uint8_t)setup->wValue;
            /*
             * Prepare class/endpoint resources before acknowledging the
             * request. The callback must leave the previous configuration
             * intact when it reports failure; USB_Control_Abort restores it
             * if this control transfer is superseded before STATUS IN.
             */
            if (device->config.set_configuration != NULL)
            {
                USB_Status_t status = device->config.set_configuration(
                    device->config.configuration_context,
                    device->control_pending_configuration);
                if (status != USB_STATUS_OK)
                {
                    device->control_pending_configuration = 0U;
                    return USB_Control_Stall(device);
                }
            }

            {
                USB_Status_t status = USB_Control_StatusIn(
                    device, USB_CONTROL_STAGE_DEFERRED_CONFIGURATION);
                if (status != USB_STATUS_OK)
                {
                    USB_Status_t rollback_status = USB_STATUS_OK;

                    if (device->config.set_configuration != NULL)
                    {
                        rollback_status = device->config.set_configuration(
                            device->config.configuration_context,
                            device->control_configuration);
                    }

                    if (rollback_status != USB_STATUS_OK)
                    {
                        /*
                         * Keep the prepared configuration transaction alive.
                         * A later SETUP/reset can retry rollback through
                         * USB_Control_Abort() instead of losing ownership of
                         * resources that were not successfully restored.
                         */
                        return USB_STATUS_ERROR;
                    }

                    device->control_pending_configuration = 0U;
                    device->control_stage = USB_CONTROL_STAGE_IDLE;
                }
                return status;
            }

        case USB_REQ_GET_STATUS:
            if (((setup->bmRequestType & USB_REQ_DIR_IN) == 0U) ||
                ((setup->bmRequestType & USB_REQ_TYPE_MASK) !=
                 USB_REQ_TYPE_STANDARD))
            {
                return USB_Control_Stall(device);
            }
            return USB_Control_GetStatus(device);

        case USB_REQ_CLEAR_FEATURE:
        case USB_REQ_SET_FEATURE:
            if ((setup->bmRequestType !=
                 (uint8_t)(recipient)) ||
                (recipient != USB_REQ_RECIPIENT_ENDPOINT) ||
                (device->state != USB_DEVICE_STATE_CONFIGURED) ||
                (setup->wValue != USB_FEATURE_ENDPOINT_HALT) ||
                ((setup->wIndex & 0xFF00U) != 0U) ||
                (USB_Control_IsValidEndpointAddress(
                    (uint8_t)setup->wIndex) == 0U) ||
                (((uint8_t)setup->wIndex & 0x0FU) == 0U) ||
                (setup->wLength != 0U))
            {
                return USB_Control_Stall(device);
            }
            if (setup->bRequest == USB_REQ_SET_FEATURE)
            {
                return USB_Endpoint_Stall(
                    device, (uint8_t)setup->wIndex) == USB_STATUS_OK
                    ? USB_Control_StatusIn(device, USB_CONTROL_STAGE_STATUS_IN)
                    : USB_Control_Stall(device);
            }
            return USB_Endpoint_ClearStall(
                device, (uint8_t)setup->wIndex) == USB_STATUS_OK
                ? USB_Control_StatusIn(device, USB_CONTROL_STAGE_STATUS_IN)
                : USB_Control_Stall(device);

        default:
            return USB_Control_Stall(device);
    }
}

static USB_Status_t USB_Control_RetryPendingEp0Close(USB_Device_t *device)
{
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        USB_Endpoint_t *endpoint = &device->endpoints[i];

        if ((endpoint->is_open != 0U) &&
            (endpoint->closing != 0U) &&
            ((endpoint->address == USB_EP0_OUT) ||
             (endpoint->address == USB_EP0_IN)))
        {
            USB_Status_t status =
                USB_Endpoint_Close(device, endpoint->address);
            if (status != USB_STATUS_OK)
            {
                return status;
            }
        }
    }

    return USB_STATUS_OK;
}

USB_Status_t USB_Control_Init(USB_Device_t *device)
{
    USB_Status_t status;

    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    /*
     * A previous EP0 pair setup may have failed while rolling back the first
     * endpoint. Retry that close before attempting to register the EP0 pair
     * again; otherwise the retained closing endpoint blocks the next open.
     */
    status = USB_Control_RetryPendingEp0Close(device);
    if (status != USB_STATUS_OK)
    {
        return status;
    }

    device->control_stage = USB_CONTROL_STAGE_IDLE;
    device->control_pending_address = 0U;
    device->control_pending_configuration = 0U;
    device->control_configuration = 0U;
    device->control_transfer_length = 0U;
    device->control_zlp_pending = 0U;
    device->control_out_buffer = NULL;
    device->control_out_capacity = 0U;
    (void)memset(device->control_status_buffer, 0,
                 sizeof(device->control_status_buffer));

    status = USB_Endpoint_Open(device, USB_EP0_OUT, USB_ENDPOINT_CONTROL,
                               USB_EP0_MAX_PACKET_SIZE, 0U);
    if (status != USB_STATUS_OK)
    {
        return status;
    }

    status = USB_Endpoint_Open(device, USB_EP0_IN, USB_ENDPOINT_CONTROL,
                               USB_EP0_MAX_PACKET_SIZE, 0U);
    if (status != USB_STATUS_OK)
    {
        USB_Status_t cleanup_status =
            USB_Endpoint_Close(device, USB_EP0_OUT);
        return (cleanup_status == USB_STATUS_OK) ? status : cleanup_status;
    }

    return USB_STATUS_OK;
}

USB_Status_t USB_Control_OnEvent(USB_Device_t *device,
                                 const USB_Event_t *event)
{
    if ((device == NULL) || (event == NULL))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    if (event->type == USB_EVENT_SETUP)
    {
        /*
         * A new SETUP supersedes any previous control transfer. Cancel both
         * directions before reusing EP0 buffers or accepting a new request.
         */
        if (USB_Control_Abort(device, 0U) != USB_STATUS_OK)
        {
            /*
             * Cancellation did not complete, so do not retry indirectly
             * through the stall path or accept the new request. The next
             * SETUP/reset event may retry the abort.
             */
            return USB_STATUS_ERROR;
        }

        /*
         * A valid SETUP token automatically clears EP0 STALL and initializes
         * the control-transfer data toggles in the USB peripheral. Do not
         * call ClearStall here: on STM32G4 that operation resets DTOG_TX to
         * DATA0, but the first control DATA IN packet must be DATA1.
         */
        device->control_setup = event->setup;
        device->control_stage = USB_CONTROL_STAGE_IDLE;
        device->control_transfer_length = 0U;
        device->control_zlp_pending = 0U;
        if ((event->setup.bmRequestType & USB_REQ_TYPE_MASK) ==
            USB_REQ_TYPE_STANDARD)
        {
            return USB_Control_HandleStandard(device);
        }

        /*
         * Class/vendor IN requests provide an application-owned response
         * buffer. The buffer must remain valid until the IN transfer ends.
         */
        if (((event->setup.bmRequestType & USB_REQ_DIR_IN) != 0U) &&
            (event->setup.wLength != 0U))
        {
            const uint8_t *buffer = NULL;
            uint16_t length = 0U;

            if (device->config.control_in_prepare == NULL)
            {
                return USB_Control_Stall(device);
            }

            if (device->config.control_in_prepare(
                    device->config.control_in_context,
                    &event->setup, &buffer, &length) != USB_STATUS_OK)
            {
                return USB_Control_Stall(device);
            }

            if ((buffer == NULL) || (length == 0U))
            {
                return USB_Control_Stall(device);
            }

            return USB_Control_Send(device, buffer, length);
        }

        /*
         * Class/vendor OUT requests with a data stage use an application-
         * supplied buffer. The HAL fills this buffer and reports one logical
         * DATA_OUT completion event when the transfer (or a short packet)
         * ends.
         */
        if (((event->setup.bmRequestType & USB_REQ_DIR_IN) == 0U) &&
            (event->setup.wLength != 0U))
        {
            if ((device->config.control_out_prepare == NULL) ||
                (device->config.control_out_complete == NULL))
            {
                return USB_Control_Stall(device);
            }

            if (device->config.control_out_prepare(
                    device->config.control_out_context,
                    &event->setup,
                    &device->control_out_buffer,
                    &device->control_out_capacity) != USB_STATUS_OK)
            {
                return USB_Control_Stall(device);
            }

            if ((device->control_out_buffer == NULL) ||
                (device->control_out_capacity < event->setup.wLength))
            {
                return USB_Control_Stall(device);
            }

            device->control_stage = USB_CONTROL_STAGE_DATA_OUT;
            return USB_Endpoint_Transfer(
                device, USB_EP0_OUT, device->control_out_buffer,
                event->setup.wLength);
        }

        if (device->config.setup_request != NULL)
        {
            return device->config.setup_request(
                device->config.setup_context, &event->setup);
        }

        return USB_Control_Stall(device);
    }

    if (event->type == USB_EVENT_DATA_IN)
    {
        if (event->endpoint_address != USB_EP0_IN)
        {
            return USB_STATUS_OK;
        }

        if (device->control_stage == USB_CONTROL_STAGE_STATUS_IN)
        {
            device->control_stage = USB_CONTROL_STAGE_IDLE;
            return USB_STATUS_OK;
        }

        if (device->control_stage == USB_CONTROL_STAGE_DATA_IN)
        {
            /*
             * The HAL completes the submitted transfer as a whole. It owns
             * packet splitting; this layer only schedules a terminating ZLP
             * when the response is shorter than wLength and packet-aligned.
             */
            if (device->control_zlp_pending != 0U)
            {
                device->control_zlp_pending = 0U;
                device->control_stage = USB_CONTROL_STAGE_DATA_IN_ZLP;
                return USB_Endpoint_Transfer(device, USB_EP0_IN, NULL, 0U);
            }

            device->control_stage = USB_CONTROL_STAGE_STATUS_OUT;
            return USB_Endpoint_Transfer(device, USB_EP0_OUT, NULL, 0U);
        }

        if (device->control_stage == USB_CONTROL_STAGE_DATA_IN_ZLP)
        {
            device->control_stage = USB_CONTROL_STAGE_STATUS_OUT;
            return USB_Endpoint_Transfer(device, USB_EP0_OUT, NULL, 0U);
        }

        if (device->control_stage == USB_CONTROL_STAGE_DEFERRED_ADDRESS)
        {
            USB_Status_t status = device->config.hal->set_address(
                device->config.hal_context, device->control_pending_address);
            if (status == USB_STATUS_OK)
            {
                device->address = device->control_pending_address;
                device->state = (device->address == 0U)
                    ? USB_DEVICE_STATE_DEFAULT
                    : USB_DEVICE_STATE_ADDRESSED;
                device->control_stage = USB_CONTROL_STAGE_IDLE;
            }
            return status;
        }

        if (device->control_stage == USB_CONTROL_STAGE_DEFERRED_CONFIGURATION)
        {
            USB_Status_t cleanup_status = USB_STATUS_OK;

            /*
             * STATUS IN has completed, so the host has accepted the new
             * configuration. Commit the protocol state before best-effort
             * endpoint teardown; never leave the host and device disagreeing
             * about the active configuration if a HAL close operation fails.
             */
            device->control_configuration =
                device->control_pending_configuration;
            device->state = (device->control_configuration == 0U)
                ? ((device->address == 0U)
                    ? USB_DEVICE_STATE_DEFAULT
                    : USB_DEVICE_STATE_ADDRESSED)
                : USB_DEVICE_STATE_CONFIGURED;
            device->control_pending_configuration = 0U;
            device->control_stage = USB_CONTROL_STAGE_IDLE;

            if (device->control_configuration == 0U)
            {
                cleanup_status =
                    USB_Control_CloseNonControlEndpoints(device);
            }
            return cleanup_status;
        }

        device->control_stage = USB_CONTROL_STAGE_IDLE;
        return USB_STATUS_OK;
    }

    if (event->type == USB_EVENT_DATA_OUT)
    {
        if (event->endpoint_address != USB_EP0_OUT)
        {
            return USB_STATUS_OK;
        }

        if (device->control_stage == USB_CONTROL_STAGE_DATA_OUT)
        {
            USB_Status_t status;

            if ((device->control_out_buffer == NULL) ||
                (event->data_length > device->control_setup.wLength) ||
                (event->data_length > device->control_out_capacity))
            {
                return USB_Control_Stall(device);
            }

            status = device->config.control_out_complete(
                device->config.control_out_context,
                &device->control_setup,
                device->control_out_buffer,
                event->data_length);
            if (status != USB_STATUS_OK)
            {
                return USB_Control_Stall(device);
            }

            device->control_out_buffer = NULL;
            device->control_out_capacity = 0U;
            return USB_Control_StatusIn(device, USB_CONTROL_STAGE_STATUS_IN);
        }

        if ((event->data_length == 0U) &&
            (device->control_stage == USB_CONTROL_STAGE_STATUS_OUT))
        {
            device->control_stage = USB_CONTROL_STAGE_IDLE;
            return USB_STATUS_OK;
        }

        return USB_Control_Stall(device);
    }

    if ((event->type == USB_EVENT_BUS_RESET) ||
        (event->type == USB_EVENT_ERROR))
    {
        /*
         * A physical bus reset always returns the USB protocol state to
         * configuration zero, even if transfer cancellation or resource
         * rollback must be retried. Use zero as the rollback target before
         * aborting a deferred SET_CONFIGURATION request.
         */
        if (event->type == USB_EVENT_BUS_RESET)
        {
            device->control_configuration = 0U;
            device->address = 0U;
            device->state = USB_DEVICE_STATE_DEFAULT;
        }

        USB_Status_t abort_status =
            USB_Control_Abort(device, (event->type == USB_EVENT_ERROR) ? 1U : 0U);

        if (event->type == USB_EVENT_ERROR)
        {
            return (event->error == USB_STATUS_OK)
                ? USB_STATUS_ERROR : event->error;
        }

        if (abort_status != USB_STATUS_OK)
        {
            return abort_status;
        }

        device->control_stage = USB_CONTROL_STAGE_IDLE;
        device->control_pending_address = 0U;
        device->control_pending_configuration = 0U;
        device->control_configuration = 0U;
        device->control_transfer_length = 0U;
        device->control_zlp_pending = 0U;
        device->control_out_buffer = NULL;
        device->control_out_capacity = 0U;
        (void)memset(device->control_status_buffer, 0,
                     sizeof(device->control_status_buffer));
        device->address = 0U;
        device->state = USB_DEVICE_STATE_DEFAULT;
        return USB_STATUS_OK;
    }

    return USB_STATUS_OK;
}
