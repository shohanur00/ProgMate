/**
 * @file usb_device.c
 * @brief MCU-independent USB device lifecycle and event dispatcher.
 */

#include "usb_device.h"

#include <stddef.h>
#include <string.h>

static uint8_t USB_Device_IsConfigValid(const USB_DeviceConfig_t *config)
{
    if ((config == NULL) || (config->controller == NULL))
    {
        return 0U;
    }

    if ((config->controller->init == NULL) ||
        (config->controller->deinit == NULL) ||
        (config->controller->connect == NULL) ||
        (config->controller->disconnect == NULL) ||
        (config->controller->endpoint_open == NULL) ||
        (config->controller->endpoint_close == NULL) ||
        (config->controller->transfer_submit == NULL) ||
        (config->controller->endpoint_stall == NULL) ||
        (config->controller->endpoint_clear_stall == NULL) ||
        (config->controller->irq_handler == NULL))
    {
        return 0U;
    }

    if ((config->class_driver != NULL) &&
        ((config->class_driver->init == NULL) ||
         (config->class_driver->deinit == NULL) ||
         (config->class_driver->on_event == NULL)))
    {
        return 0U;
    }

    return 1U;
}

USB_Status_t USB_Device_Init(USB_Device_t *device,
                             const USB_DeviceConfig_t *config)
{
    if ((device == NULL) || (USB_Device_IsConfigValid(config) == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    (void)memset(device, 0, sizeof(*device));

    device->config = *config;
    device->state = USB_DEVICE_STATE_DETACHED;
    device->speed = USB_SPEED_UNKNOWN;

    USB_Status_t status =
        device->config.controller->init(device->config.controller_context);

    if (status != USB_STATUS_OK)
    {
        return status;
    }

    if (device->config.class_driver != NULL)
    {
        status = device->config.class_driver->init(
            device->config.class_context);

        if (status != USB_STATUS_OK)
        {
            device->config.controller->deinit(
                device->config.controller_context);
            return status;
        }
    }

    device->initialized = 1U;
    return USB_STATUS_OK;
}

USB_Status_t USB_Device_Start(USB_Device_t *device)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    if (device->started != 0U)
    {
        return USB_STATUS_BUSY;
    }

    USB_Status_t status =
        device->config.controller->connect(device->config.controller_context);

    if (status != USB_STATUS_OK)
    {
        return status;
    }

    device->started = 1U;
    device->state = USB_DEVICE_STATE_ATTACHED;

    return USB_STATUS_OK;
}

void USB_Device_Stop(USB_Device_t *device)
{
    if ((device == NULL) || (device->initialized == 0U))
    {
        return;
    }

    if (device->started != 0U)
    {
        device->config.controller->disconnect(
            device->config.controller_context);
    }

    if (device->config.class_driver != NULL)
    {
        device->config.class_driver->deinit(device->config.class_context);
    }

    device->config.controller->deinit(device->config.controller_context);

    device->state = USB_DEVICE_STATE_DETACHED;
    device->speed = USB_SPEED_UNKNOWN;
    device->started = 0U;
    device->initialized = 0U;
}

USB_Status_t USB_Device_OnEvent(USB_Device_t *device,
                                const USB_Event_t *event)
{
    if ((device == NULL) || (event == NULL) ||
        (device->initialized == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    switch (event->type)
    {
        case USB_EVENT_BUS_RESET:
            device->state = USB_DEVICE_STATE_DEFAULT;
            device->speed = event->speed;
            break;

        case USB_EVENT_SUSPEND:
            if ((device->state != USB_DEVICE_STATE_DETACHED) &&
                (device->state != USB_DEVICE_STATE_SUSPENDED))
            {
                device->state_before_suspend = device->state;
                device->state = USB_DEVICE_STATE_SUSPENDED;
            }
            break;

        case USB_EVENT_RESUME:
            if (device->state == USB_DEVICE_STATE_SUSPENDED)
            {
                device->state = device->state_before_suspend;
            }
            break;

        default:
            break;
    }

    if (device->config.class_driver != NULL)
    {
        return device->config.class_driver->on_event(
            device->config.class_context, event);
    }

    return USB_STATUS_OK;
}

USB_DeviceState_t USB_Device_GetState(const USB_Device_t *device)
{
    if (device == NULL)
    {
        return USB_DEVICE_STATE_DETACHED;
    }

    return device->state;
}

USB_Speed_t USB_Device_GetSpeed(const USB_Device_t *device)
{
    if (device == NULL)
    {
        return USB_SPEED_UNKNOWN;
    }

    return device->speed;
}
