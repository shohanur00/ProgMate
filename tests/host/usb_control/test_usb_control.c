#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../Drivers/usb/core/usb_device.h"
#include "../../../Drivers/usb/core/usb_control.h"

typedef struct
{
    uint8_t address;
    uint8_t last_endpoint;
    uint8_t last_stalled_endpoint;
    uint8_t stall_count;
    uint8_t open_count;
    uint8_t set_address_count;
    uint8_t last_set_address;
    uint8_t last_configuration;
    uint8_t configuration_count;
    uint8_t *last_buffer;
    uint16_t last_length;
} MockUsb_t;

static const uint8_t g_device_descriptor[] =
{
    18U, 1U, 0x00U, 0x02U, 0U, 0U, 0U, 64U,
    0x34U, 0x12U, 0x78U, 0x56U, 0x00U, 0x01U, 1U, 2U, 3U, 1U
};

static USB_Status_t Mock_Init(void *context)
{
    (void)context;
    return USB_STATUS_OK;
}

static void Mock_Deinit(void *context)
{
    (void)context;
}

static USB_Status_t Mock_Connect(void *context)
{
    (void)context;
    return USB_STATUS_OK;
}

static void Mock_Disconnect(void *context)
{
    (void)context;
}

static USB_Status_t Mock_SetAddress(void *context, uint8_t address)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->set_address_count++;
    mock->last_set_address = address;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_EndpointOpen(void *context, uint8_t address,
                                      USB_EndpointType_t type,
                                      uint16_t max_packet_size,
                                      uint8_t interval)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)type;
    (void)max_packet_size;
    (void)interval;
    mock->open_count++;
    mock->last_endpoint = address;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_EndpointClose(void *context, uint8_t address)
{
    (void)context;
    (void)address;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_Transfer(void *context, uint8_t address,
                                  uint8_t *buffer, uint16_t length)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->last_endpoint = address;
    mock->last_buffer = buffer;
    mock->last_length = length;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_Stall(void *context, uint8_t address)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->stall_count++;
    mock->last_stalled_endpoint = address;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_ClearStall(void *context, uint8_t address)
{
    (void)context;
    (void)address;
    return USB_STATUS_OK;
}

static void Mock_Irq(void *context)
{
    (void)context;
}

static USB_Status_t Mock_GetDescriptor(void *context, uint8_t type,
                                       uint8_t index, uint16_t language,
                                       const uint8_t **descriptor,
                                       uint16_t *length)
{
    (void)context;
    (void)language;
    if ((type != 1U) || (index != 0U))
    {
        return USB_STATUS_UNSUPPORTED;
    }
    *descriptor = g_device_descriptor;
    *length = (uint16_t)sizeof(g_device_descriptor);
    return USB_STATUS_OK;
}

static USB_Status_t Mock_SetConfiguration(void *context,
                                          uint8_t configuration)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->configuration_count++;
    mock->last_configuration = configuration;
    return USB_STATUS_OK;
}

static const USB_HAL_Driver_t g_mock_hal =
{
    Mock_Init,
    Mock_Deinit,
    Mock_Connect,
    Mock_Disconnect,
    Mock_SetAddress,
    Mock_EndpointOpen,
    Mock_EndpointClose,
    Mock_Transfer,
    Mock_Stall,
    Mock_ClearStall,
    Mock_Irq
};

static void SendSetup(USB_Device_t *device, uint8_t request_type,
                      uint8_t request, uint16_t value,
                      uint16_t index, uint16_t length)
{
    USB_Event_t event;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = request_type;
    event.setup.bRequest = request;
    event.setup.wValue = value;
    event.setup.wIndex = index;
    event.setup.wLength = length;
    USB_Status_t status = USB_Device_OnEvent(device, &event);
    assert((status == USB_STATUS_OK) ||
           (status == USB_STATUS_UNSUPPORTED));
}

static void SendInComplete(USB_Device_t *device)
{
    USB_Event_t event;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_IN;
    event.endpoint_address = 0x80U;
    assert(USB_Device_OnEvent(device, &event) == USB_STATUS_OK);
}

static void TestSetAddressAndConfiguration(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.open_count == 2U);

    SendSetup(&device, 0x00U, 0x05U, 7U, 0U, 0U);
    assert(mock.last_endpoint == 0x80U);
    assert(mock.last_length == 0U);
    assert(mock.set_address_count == 0U);

    SendInComplete(&device);
    assert(mock.set_address_count == 1U);
    assert(mock.last_set_address == 7U);
    assert(device.address == 7U);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);

    SendSetup(&device, 0x00U, 0x09U, 1U, 0U, 0U);
    SendInComplete(&device);
    assert(mock.configuration_count == 1U);
    assert(mock.last_configuration == 1U);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);
    assert(device.control_configuration == 1U);
}

static void TestInvalidConfigurationStalls(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    device.state = USB_DEVICE_STATE_ADDRESSED;
    device.address = 3U;

    SendSetup(&device, 0x00U, 0x09U, 2U, 0U, 0U);
    assert(mock.stall_count == 2U);
    assert(device.control_configuration == 0U);
}

static void TestGetDescriptorAndStatusStages(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    SendSetup(&device, 0x80U, 0x06U, 0x0100U, 0U, 18U);
    assert(mock.last_endpoint == 0x80U);
    assert(mock.last_buffer == (uint8_t *)g_device_descriptor);
    assert(mock.last_length == sizeof(g_device_descriptor));

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_IN;
    event.endpoint_address = 0x80U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.last_endpoint == 0x00U);
    assert(mock.last_length == 0U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x00U;
    event.data_length = 0U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    SendSetup(&device, 0x80U, 0x00U, 0U, 0U, 2U);
    assert(mock.last_endpoint == 0x80U);
    assert(mock.last_length == 2U);
    assert(mock.last_buffer != NULL);
    assert(mock.last_buffer[0] == 0U && mock.last_buffer[1] == 0U);
}

int main(void)
{
    TestSetAddressAndConfiguration();
    TestInvalidConfigurationStalls();
    TestGetDescriptorAndStatusStages();
    puts("usb control host tests: PASS");
    return 0;
}
