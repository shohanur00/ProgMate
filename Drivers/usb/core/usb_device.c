/**
 * @file usb_device.c
 * @brief USB device lifecycle and class event dispatch.
 */
#include "usb_device.h"
#include "usb_control.h"
#include "logger/frontend/logger.h"

#include <stddef.h>
#include <string.h>

static uint8_t USB_Device_ConfigValid(const USB_DeviceConfig_t *config)
{
    if ((config == NULL) || (config->hal == NULL) ||
        (config->configuration_count > USB_DEVICE_MAX_CONFIGURATIONS) ||
        ((config->configuration_count != 0U) &&
         (config->get_descriptor == NULL)))
    {
        return 0U;
    }

    if ((config->hal->init == NULL) ||
        (config->hal->deinit == NULL) ||
        (config->hal->connect == NULL) ||
        (config->hal->disconnect == NULL) ||
        (config->hal->set_address == NULL) ||
        (config->hal->endpoint_open == NULL) ||
        (config->hal->endpoint_close == NULL) ||
        (config->hal->transfer_submit == NULL) ||
        (config->hal->endpoint_stall == NULL) ||
        (config->hal->endpoint_clear_stall == NULL) ||
        (config->hal->irq_handler == NULL) ||
        (config->hal->transfer_cancel == NULL))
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
    USB_Status_t status;

    if ((device == NULL) || (USB_Device_ConfigValid(config) == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    (void)memset(device, 0, sizeof(*device));
    device->config = *config;
    device->state = USB_DEVICE_STATE_DETACHED;
    device->speed = USB_SPEED_UNKNOWN;

    LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: HAL init CALL");
    status = device->config.hal->init(device->config.hal_context);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: HAL init RETURN status=%u",
             (unsigned int)status);
    if (status != USB_STATUS_OK)
    {
        return status;
    }

    device->initialized = 1U;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: device initialized");

    if (device->config.class_driver != NULL)
    {
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: class init CALL");
        status = device->config.class_driver->init(
            device->config.class_context);
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: class init RETURN status=%u",
                 (unsigned int)status);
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
    USB_Status_t status;

    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }
    if ((device->started != 0U) || (device->stop_pending != 0U))
    {
        return USB_STATUS_BUSY;
    }

    LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: device START connect CALL");
    status = device->config.hal->connect(device->config.hal_context);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: device START connect RETURN status=%u",
             (unsigned int)status);
    if (status == USB_STATUS_OK)
    {
        device->started = 1U;
        device->state = USB_DEVICE_STATE_ATTACHED;
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: device ATTACHED state=%u address=%u",
                 (unsigned int)device->state, (unsigned int)device->address);
    }
    else
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB CORE: device START FAILED status=%u",
                  (unsigned int)status);
    }
    return status;
}

USB_Status_t USB_Device_Stop(USB_Device_t *device)
{
    USB_Status_t result = USB_STATUS_OK;
    uint32_t i;

    if ((device == NULL) || (device->initialized == 0U))
    {
        return USB_STATUS_NOT_INITIALIZED;
    }

    /*
     * Once teardown starts, reject Start() until Stop() has completed.
     * A failed cleanup must be retried rather than reconnecting with a
     * partially released endpoint/control state.
     */
    device->stop_pending = 1U;

    /*
     * Disconnect first so the host cannot start new transactions while
     * software cancels transfers and releases endpoint resources.
     */
    if (device->started != 0U)
    {
        device->config.hal->disconnect(device->config.hal_context);
        device->started = 0U;
    }

    device->state = USB_DEVICE_STATE_DETACHED;
    device->speed = USB_SPEED_UNKNOWN;

    /* Do not deinitialize the class or HAL while DMA may own a buffer. */
    if (USB_Control_Deinit(device) != USB_STATUS_OK)
    {
        return USB_STATUS_ERROR;
    }

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        uint8_t address;

        if (device->endpoints[i].is_open == 0U)
        {
            continue;
        }

        address = device->endpoints[i].address;
        if (USB_Endpoint_Close(device, address) != USB_STATUS_OK)
        {
            result = USB_STATUS_ERROR;
        }
    }

    if (result != USB_STATUS_OK)
    {
        return result;
    }

    if (device->config.class_driver != NULL)
    {
        device->config.class_driver->deinit(device->config.class_context);
    }
    device->config.hal->deinit(device->config.hal_context);

    (void)memset(device->endpoints, 0, sizeof(device->endpoints));
    device->address = 0U;
    device->control_configuration = 0U;
    device->remote_wakeup_enabled = 0U;
    device->state_before_suspend = USB_DEVICE_STATE_DETACHED;
    device->bus_reset_pending = 0U;
    device->stop_pending = 0U;
    device->initialized = 0U;

    return USB_STATUS_OK;
}

static uint8_t USB_Device_IsEndpointOpen(const USB_Device_t *device,
                                             uint8_t endpoint_address)
{
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        if ((device->endpoints[i].is_open != 0U) &&
            (device->endpoints[i].closing == 0U) &&
            (device->endpoints[i].address == endpoint_address))
        {
            return 1U;
        }
    }

    return 0U;
}

USB_Status_t USB_Device_OnEvent(USB_Device_t *device,
                                const USB_Event_t *event)
{
    USB_Status_t status = USB_STATUS_OK;

    if ((device == NULL) || (event == NULL) ||
        (device->initialized == 0U))
    {
        return USB_STATUS_INVALID_PARAM;
    }

    /*
     * Stop() disconnects the bus before releasing transfers and endpoints.
     * Do not process queued IRQ events while teardown is pending: they must
     * not reach EP0 state machines or class callbacks after disconnect.
     * Stop() itself retries cancellation and cleanup as needed.
     */
    if (device->stop_pending != 0U)
    {
        return USB_STATUS_BUSY;
    }

    /*
     * If a previous physical bus reset could not finish cancellation or
     * endpoint reinitialization, retry that recovery before processing any
     * subsequent bus event. The saved speed is the speed reported by reset.
     */
    if ((device->bus_reset_pending != 0U) &&
        (event->type != USB_EVENT_BUS_RESET))
    {
        USB_Event_t reset_event = {0};
        reset_event.type = USB_EVENT_BUS_RESET;
        reset_event.speed = device->speed;
        status = USB_Device_OnEvent(device, &reset_event);
        if (status != USB_STATUS_OK)
        {
            return status;
        }
    }

    /*
     * Completion events are meaningful only while their endpoint is open.
     * Ignore late or malformed events for endpoints that have been closed;
     * in particular, do not expose them to a class driver after teardown.
     */
    if (((event->type == USB_EVENT_DATA_IN) ||
         (event->type == USB_EVENT_DATA_OUT)) &&
        (USB_Device_IsEndpointOpen(device, event->endpoint_address) == 0U))
    {
        return USB_STATUS_OK;
    }

    if (event->type == USB_EVENT_BUS_RESET)
    {
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: BUS RESET received speed=%u state_before=%u address=%u config=%u",
                 (unsigned int)event->speed, (unsigned int)device->state,
                 (unsigned int)device->address,
                 (unsigned int)device->control_configuration);
        /*
         * The physical reset has already invalidated the old USB address and
         * configuration. Publish that protocol state immediately, even when
         * software cleanup needs another attempt.
         */
        device->bus_reset_pending = 1U;
        device->state = USB_DEVICE_STATE_DEFAULT;
        device->speed = event->speed;
        device->address = 0U;
        device->remote_wakeup_enabled = 0U;
        device->state_before_suspend = USB_DEVICE_STATE_DEFAULT;

        status = USB_Control_OnEvent(device, event);
        if (status != USB_STATUS_OK)
        {
            return status;
        }

        /*
         * EP0 cancellation is handled by USB_Control_OnEvent(). If a prior
         * EP0 initialization rollback could not close an endpoint, finish
         * that close before clearing the endpoint registry. Otherwise the
         * retained HAL resource would be silently forgotten on reset retry.
         */
        {
            uint32_t i;

            for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
            {
                USB_Endpoint_t *endpoint = &device->endpoints[i];

                if ((endpoint->is_open != 0U) &&
                    (endpoint->closing != 0U) &&
                    ((endpoint->address & 0x0FU) == 0U))
                {
                    status = USB_Endpoint_Close(device, endpoint->address);
                    if (status != USB_STATUS_OK)
                    {
                        return status;
                    }
                }
            }
        }

        /*
         * Cancel and explicitly close every non-control endpoint before
         * dropping its software record. A physical bus reset may reset
         * controller state, but the portable core must not assume that every
         * HAL does so.
         *
         * Keep the registry intact if cancellation or close fails. A later
         * event retries both operations; the HAL close hook must therefore
         * be safe to retry and return OK when the endpoint is already closed.
         */
        {
            uint32_t i;

            for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
            {
                uint8_t endpoint_address;

                if ((device->endpoints[i].is_open == 0U) ||
                    ((device->endpoints[i].address & 0x0FU) == 0U))
                {
                    continue;
                }

                endpoint_address = device->endpoints[i].address;
                status = device->config.hal->transfer_cancel(
                    device->config.hal_context, endpoint_address);
                if (status != USB_STATUS_OK)
                {
                    return status;
                }

                status = device->config.hal->endpoint_close(
                    device->config.hal_context, endpoint_address);
                if (status != USB_STATUS_OK)
                {
                    return status;
                }
            }
        }

        /*
         * Every non-control endpoint is now quiescent and closed. Rebuild
         * the control endpoint pair against the reset controller state.
         */
        (void)memset(device->endpoints, 0, sizeof(device->endpoints));
        status = USB_Control_Init(device);
        if (status != USB_STATUS_OK)
        {
            return status;
        }
        device->bus_reset_pending = 0U;
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: BUS RESET recovery COMPLETE EP0 ready state=%u",
                 (unsigned int)device->state);
    }
    else if (event->type == USB_EVENT_SUSPEND)
    {
        if ((device->state != USB_DEVICE_STATE_DETACHED) &&
            (device->state != USB_DEVICE_STATE_SUSPENDED))
        {
            device->state_before_suspend = device->state;
            device->state = USB_DEVICE_STATE_SUSPENDED;
        }
    }
    else if (event->type == USB_EVENT_RESUME)
    {
        if (device->state == USB_DEVICE_STATE_SUSPENDED)
        {
            device->state = device->state_before_suspend;
        }
    }

    if (event->type == USB_EVENT_SETUP)
    {
        LOG_INFO(LOG_MODULE_SYSTEM, "USB CORE: SETUP bmReq=%02X bReq=%02X wValue=%04X wIndex=%04X wLength=%u",
                 (unsigned int)event->setup.bmRequestType,
                 (unsigned int)event->setup.bRequest,
                 (unsigned int)event->setup.wValue,
                 (unsigned int)event->setup.wIndex,
                 (unsigned int)event->setup.wLength);
    }

    if ((event->type == USB_EVENT_SETUP) ||
        (event->type == USB_EVENT_DATA_IN) ||
        (event->type == USB_EVENT_DATA_OUT) ||
        (event->type == USB_EVENT_ERROR))
    {
        status = USB_Control_OnEvent(device, event);
        if (status != USB_STATUS_OK &&
            status != USB_STATUS_UNSUPPORTED)
        {
            return status;
        }
    }

    if (device->config.class_driver != NULL)
    {
        USB_Status_t class_status = device->config.class_driver->on_event(
            device->config.class_context, event);
        /*
         * A stalled/unsupported control request is not a fatal event-routing
         * failure. Still propagate a class-driver failure instead of hiding
         * it behind USB_STATUS_UNSUPPORTED. Preserve UNSUPPORTED when the
         * class driver successfully observes the event.
         */
        if ((status == USB_STATUS_OK) ||
            ((status == USB_STATUS_UNSUPPORTED) &&
             (class_status != USB_STATUS_OK)))
        {
            status = class_status;
        }
    }

    return status;
}

USB_DeviceState_t USB_Device_GetState(const USB_Device_t *device)
{
    return (device == NULL) ? USB_DEVICE_STATE_DETACHED : device->state;
}

USB_Speed_t USB_Device_GetSpeed(const USB_Device_t *device)
{
    return (device == NULL) ? USB_SPEED_UNKNOWN : device->speed;
}
