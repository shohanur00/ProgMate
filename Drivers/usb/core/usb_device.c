/**
 * @file usb_device.c
 * @brief USB device lifecycle and class event dispatch.
 */

#include "usb_device.h"

#include <stddef.h>
#include <string.h>

static uint8_t USB_Device_ConfigValid(const USB_DeviceConfig_t *config)
{
    if ((config == NULL) || (config->hal == NULL))
    {
        return 0U;
    }

    if ((config->hal->init == NULL) ||
        (config->hal->deinit == NULL) ||
        (config->hal->connect == NULL) ||
        (config->hal->disconnect == NULL) ||
        (config->hal->endpoint_open == NULL) ||
        (config->hal->endpoint_close == NULL) ||
        (config->hal->transfer_submit == NULL) ||
        (config->hal->endpoint_stall == NULL) ||
        (config->hal->endpoint_clear_stall == NULL) ||
        (config->hal->irq_handler == NULL))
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
    if ((device == NULL) || (USB_Device_ConfigValid(config) == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    (void)memset(device, 0, sizeof(*device));

    device->config = *config;
    device->state = USB_DEVICE_STATE_DETACHED;
    device->speed = USB_SPEED_UNKNOWN;

    USB_Status_t status =
        device->config.hal->init(device->config.hal_context);

    if (status != USB_STATUS_OK)
    {
        return status;
    }

    /*
     * Mark the device initialized before class initialization because a
     * class driver may need to configure its endpoints from its init hook.
     */
    device->initialized = 1U;

    if (device->config.class_driver != NULL)
    {
        status = device->config.class_driver->init(
            device->config.class_context);

        if (status != USB_STATUS_OK)
        {
            device->initialized = 0U;
            device->config.hal->deinit(device->config.hal_context);
            return status;
        }
    }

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
        device->config.hal->connect(device->config.hal_context);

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
        device->config.hal->disconnect(device->config.hal_context);
    }

    if (device->config.class_driver != NULL)
    {
        device->config.class_driver->deinit(device->config.class_context);
    }

    device->config.hal->deinit(device->config.hal_context);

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
    return (device == NULL) ? USB_DEVICE_STATE_DETACHED : device->state;
}

USB_Speed_t USB_Device_GetSpeed(const USB_Device_t *device)
{
    return (device == NULL) ? USB_SPEED_UNKNOWN : device->speed;
}
