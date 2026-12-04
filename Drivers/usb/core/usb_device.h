/**
 * @file usb_device.h
 * @brief USB device instance and lifecycle API.
 *
 * The device object binds one hardware backend and one optional USB class
 * driver. Protocol handling remains in the portable USB core.
 */
#ifndef USB_DEVICE_H
#define USB_DEVICE_H

#include "usb_types.h"
#include "usb_endpoint.h"
#include "../hal/usb_hal.h"
#include "../class/usb_class.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef USB_Status_t (*USB_GetDescriptor_t)(
    void *context, uint8_t descriptor_type, uint8_t descriptor_index,
    uint16_t language_id, const uint8_t **descriptor,
    uint16_t *descriptor_length);

typedef USB_Status_t (*USB_SetupRequest_t)(
    void *context, const USB_SetupPacket_t *setup);

/*
 * Prepare a class/vendor control OUT data stage. The callback supplies a
 * writable buffer and its capacity; the buffer must remain valid until the
 * matching completion callback is invoked or the transfer is cancelled.
 */
typedef USB_Status_t (*USB_ControlInPrepare_t)(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t **buffer, uint16_t *length);

/* Prepare a class/vendor control OUT data stage. */
typedef USB_Status_t (*USB_ControlOutPrepare_t)(
    void *context, const USB_SetupPacket_t *setup,
    uint8_t **buffer, uint16_t *capacity);

/* Called once after the complete OUT data stage has been received. */
typedef USB_Status_t (*USB_ControlOutComplete_t)(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t *data, uint16_t length);

/* Optional notification when a prepared OUT data stage is abandoned. */
typedef void (*USB_ControlOutCancel_t)(
    void *context, const USB_SetupPacket_t *setup);

/*
 * Prepare the requested configuration before EP0 STATUS IN. The callback
 * must be atomic on failure and accept the currently active configuration
 * again to roll back a request that is superseded before STATUS IN completes.
 */
typedef USB_Status_t (*USB_SetConfiguration_t)(
    void *context, uint8_t configuration);

typedef struct
{
    const USB_HAL_Driver_t *hal;
    void *hal_context;

    const USB_ClassDriver_t *class_driver;
    void *class_context;

    USB_GetDescriptor_t get_descriptor;
    uint8_t configuration_count;
    void *descriptor_context;
    USB_SetupRequest_t setup_request;
    void *setup_context;
    USB_ControlInPrepare_t control_in_prepare;
    void *control_in_context;
    USB_ControlOutPrepare_t control_out_prepare;
    USB_ControlOutComplete_t control_out_complete;
    void *control_out_context;
    USB_ControlOutCancel_t control_out_cancel;
    USB_SetConfiguration_t set_configuration;
    void *configuration_context;

} USB_DeviceConfig_t;

struct USB_Device
{
    USB_DeviceConfig_t config;

    USB_DeviceState_t state;
    USB_DeviceState_t state_before_suspend;
    USB_Speed_t speed;

    USB_Endpoint_t endpoints[USB_DEVICE_MAX_ENDPOINTS];

    USB_SetupPacket_t control_setup;
    uint8_t address;
    uint8_t self_powered;
    uint8_t remote_wakeup_enabled;

    /*
     * EP0 control-transfer state is owned by each device instance. This
     * prevents independent USB devices from sharing pending request state.
     */
    uint8_t control_stage;
    uint8_t control_pending_address;
    uint8_t control_pending_configuration;
    uint8_t control_configuration;
    uint16_t control_transfer_length;
    uint8_t control_zlp_pending;
    uint8_t *control_out_buffer;
    uint16_t control_out_capacity;
    uint8_t control_status_buffer[2];

    uint8_t initialized;
    uint8_t started;
    uint8_t stop_pending;
    uint8_t bus_reset_pending;
};

USB_Status_t USB_Device_Init(USB_Device_t *device,
                             const USB_DeviceConfig_t *config);
USB_Status_t USB_Device_Start(USB_Device_t *device);
USB_Status_t USB_Device_Stop(USB_Device_t *device);
USB_Status_t USB_Device_OnEvent(USB_Device_t *device,
                                const USB_Event_t *event);
USB_DeviceState_t USB_Device_GetState(const USB_Device_t *device);
USB_Speed_t USB_Device_GetSpeed(const USB_Device_t *device);

#ifdef __cplusplus
}
#endif

#endif /* USB_DEVICE_H */
