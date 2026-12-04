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
    uint8_t close_count;
    uint8_t set_address_count;
    uint8_t last_set_address;
    uint8_t last_configuration;
    uint8_t configuration_count;
    uint8_t fail_open_enabled;
    uint8_t fail_open_endpoint;
    uint8_t fail_close_enabled;
    uint8_t fail_clear_stall_enabled;
    uint8_t fail_clear_stall_endpoint;
    uint8_t clear_stall_count;
    uint8_t fail_transfer_enabled;
    uint8_t fail_transfer_endpoint;
    uint16_t fail_transfer_length;
    uint8_t fail_configuration_enabled;
    uint8_t fail_configuration_value;
    uint8_t fail_cancel_enabled;
    uint8_t fail_cancel_endpoint;
    uint8_t *last_buffer;
    uint16_t last_length;
    uint8_t transfer_count;
    uint16_t transfer_lengths[4];
    uint8_t transfer_endpoints[4];
    uint8_t out_data[64];
    uint8_t out_complete_count;
    uint16_t out_complete_length;
    uint8_t cancel_count;
    uint8_t out_cancel_count;
    uint8_t connect_count;
    uint8_t fail_connect_enabled;
    uint8_t disconnect_count;
    uint8_t hal_deinit_count;
    uint8_t class_init_count;
    uint8_t class_deinit_count;
    uint8_t class_event_count;
    USB_Status_t class_event_status;
    uint8_t fail_disconnect_enabled;
} MockUsb_t;

static const uint8_t g_large_descriptor_128[128] = {0x80U};
static const uint8_t g_large_descriptor_130[130] = {0x82U};

static const uint8_t g_device_descriptor[] =
{
    18U, 1U, 0x00U, 0x02U, 0U, 0U, 0U, 64U,
    0x34U, 0x12U, 0x78U, 0x56U, 0x00U, 0x01U, 1U, 2U, 3U, 1U
};

static const uint8_t g_configuration_descriptor[] =
{
    9U, 2U, 9U, 0U, 0U, 5U, 0U, 0x80U, 50U
};

static USB_Status_t Mock_Init(void *context)
{
    (void)context;
    return USB_STATUS_OK;
}

static void Mock_Deinit(void *context)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->hal_deinit_count++;
}

static USB_Status_t Mock_Connect(void *context)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->connect_count++;
    if (mock->fail_connect_enabled != 0U)
    {
        mock->fail_connect_enabled = 0U;
        return USB_STATUS_ERROR;
    }
    return USB_STATUS_OK;
}

static void Mock_Disconnect(void *context)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->disconnect_count++;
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
    if ((mock->fail_open_enabled != 0U) &&
        (mock->fail_open_endpoint == address))
    {
        return USB_STATUS_ERROR;
    }
    mock->open_count++;
    mock->last_endpoint = address;
    return USB_STATUS_OK;
}

static USB_Status_t Mock_EndpointClose(void *context, uint8_t address)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)address;
    mock->close_count++;
    return (mock->fail_close_enabled != 0U)
        ? USB_STATUS_ERROR : USB_STATUS_OK;
}

static USB_Status_t Mock_Transfer(void *context, uint8_t address,
                                  uint8_t *buffer, uint16_t length)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->last_endpoint = address;
    mock->last_buffer = buffer;
    mock->last_length = length;
    if (mock->transfer_count < 4U)
    {
        mock->transfer_lengths[mock->transfer_count] = length;
        mock->transfer_endpoints[mock->transfer_count] = address;
    }
    mock->transfer_count++;
    if ((mock->fail_transfer_enabled != 0U) &&
        (mock->fail_transfer_endpoint == address) &&
        (mock->fail_transfer_length == length))
    {
        return USB_STATUS_ERROR;
    }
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
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->clear_stall_count++;
    if ((mock->fail_clear_stall_enabled != 0U) &&
        (mock->fail_clear_stall_endpoint == address))
    {
        mock->fail_clear_stall_enabled = 0U;
        return USB_STATUS_ERROR;
    }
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
    if ((index != 0U) || (descriptor == NULL) || (length == NULL))
    {
        return USB_STATUS_UNSUPPORTED;
    }
    if (type == 1U)
    {
        *descriptor = g_device_descriptor;
        *length = (uint16_t)sizeof(g_device_descriptor);
    }
    else if (type == 2U)
    {
        *descriptor = g_large_descriptor_128;
        *length = (uint16_t)sizeof(g_large_descriptor_128);
    }
    else if (type == 3U)
    {
        *descriptor = g_large_descriptor_130;
        *length = (uint16_t)sizeof(g_large_descriptor_130);
    }
    else
    {
        return USB_STATUS_UNSUPPORTED;
    }
    return USB_STATUS_OK;
}

static USB_Status_t Mock_GetConfigurationDescriptor(
    void *context, uint8_t type, uint8_t index, uint16_t language,
    const uint8_t **descriptor, uint16_t *length)
{
    (void)context;
    (void)language;
    if ((type != 2U) || (index != 0U) ||
        (descriptor == NULL) || (length == NULL))
    {
        return USB_STATUS_UNSUPPORTED;
    }
    *descriptor = g_configuration_descriptor;
    *length = (uint16_t)sizeof(g_configuration_descriptor);
    return USB_STATUS_OK;
}

static USB_Status_t Mock_SetConfiguration(void *context,
                                          uint8_t configuration)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->configuration_count++;
    mock->last_configuration = configuration;
    if ((mock->fail_configuration_enabled != 0U) &&
        (mock->fail_configuration_value == configuration))
    {
        mock->fail_configuration_enabled = 0U;
        return USB_STATUS_ERROR;
    }
    return USB_STATUS_OK;
}


static USB_Status_t Mock_ControlOutPrepare(
    void *context, const USB_SetupPacket_t *setup,
    uint8_t **buffer, uint16_t *capacity)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)setup;
    *buffer = mock->out_data;
    *capacity = (uint16_t)sizeof(mock->out_data);
    return USB_STATUS_OK;
}

static USB_Status_t Mock_ControlOutComplete(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t *data, uint16_t length)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)setup;
    assert(data == mock->out_data);
    mock->out_complete_count++;
    mock->out_complete_length = length;
    return USB_STATUS_OK;
}


static USB_Status_t Mock_TransferCancel(void *context, uint8_t endpoint)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)endpoint;
    mock->cancel_count++;
    if ((mock->fail_cancel_enabled != 0U) &&
        (mock->fail_cancel_endpoint == endpoint))
    {
        mock->fail_cancel_enabled = 0U;
        return USB_STATUS_ERROR;
    }
    return USB_STATUS_OK;
}

static void Mock_ControlOutCancel(
    void *context, const USB_SetupPacket_t *setup)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)setup;
    /*
     * The controller must have stopped EP0 transfers before the application
     * is told that its OUT buffer can be reused.
     */
    assert(mock->cancel_count >= 3U);
    mock->out_cancel_count++;
}

static USB_Status_t Mock_ClassInit(void *context)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->class_init_count++;
    return USB_STATUS_OK;
}

static void Mock_ClassDeinit(void *context)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    mock->class_deinit_count++;
}

static USB_Status_t Mock_ClassEvent(void *context, const USB_Event_t *event)
{
    MockUsb_t *mock = (MockUsb_t *)context;
    (void)event;
    mock->class_event_count++;
    return mock->class_event_status;
}

static const USB_ClassDriver_t g_mock_class =
{
    Mock_ClassInit,
    Mock_ClassDeinit,
    Mock_ClassEvent
};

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
    Mock_Irq,
    Mock_TransferCancel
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

static void SendBusReset(USB_Device_t *device)
{
    USB_Event_t event;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    assert(USB_Device_OnEvent(device, &event) == USB_STATUS_OK);
}

static uint32_t CountOpenEndpoints(const USB_Device_t *device)
{
    uint32_t count = 0U;
    uint32_t i;

    for (i = 0U; i < USB_DEVICE_MAX_ENDPOINTS; i++)
    {
        if (device->endpoints[i].is_open != 0U)
        {
            count++;
        }
    }
    return count;
}

static void TestSetAddressAndConfiguration(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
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

    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    /* Configuration resources are prepared before STATUS IN completes. */
    assert(mock.configuration_count == 1U);
    assert(mock.last_configuration == 5U);
    SendInComplete(&device);
    assert(mock.configuration_count == 1U);
    assert(mock.last_configuration == 5U);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);
    assert(device.control_configuration == 5U);

    /* A superseding SETUP must roll back an uncommitted configuration. */
    SendSetup(&device, 0x00U, 0x09U, 0U, 0U, 0U);
    assert(mock.last_configuration == 0U);
    assert(mock.configuration_count == 2U);
    SendSetup(&device, 0x80U, 0x08U, 0U, 0U, 1U);
    assert(mock.last_configuration == 5U);
    assert(mock.configuration_count == 3U);
    assert(device.control_configuration == 5U);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);

    /* Unconfiguration must close every non-control endpoint. */
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Open(&device, 0x81U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(CountOpenEndpoints(&device) == 4U);

    SendSetup(&device, 0x00U, 0x09U, 0U, 0U, 0U);
    SendInComplete(&device);
    assert(device.control_configuration == 0U);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);
    assert(CountOpenEndpoints(&device) == 2U);
    assert(mock.close_count == 2U);
}

static void TestConfigurationRollbackFailureCanBeRetried(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 6U, 0U, 0U);
    SendInComplete(&device);

    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    assert(device.control_stage == 7U); /* deferred configuration */
    assert(mock.last_configuration == 5U);

    /* First rollback fails: the pending transaction must remain retryable. */
    mock.fail_configuration_enabled = 1U;
    mock.fail_configuration_value = 0U;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x80U;
    event.setup.bRequest = 0x08U;
    event.setup.wLength = 1U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.control_stage == 7U);
    assert(device.control_pending_configuration == 5U);
    assert(device.control_configuration == 0U);

    /* A subsequent abort retries rollback, then processes the new SETUP. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.configuration_count == 3U);
    assert(mock.last_configuration == 0U);
    assert(device.control_configuration == 0U);
    assert(device.control_stage == 1U); /* GET_CONFIGURATION DATA IN */
}

static void TestConfigurationCommitSurvivesEndpointCloseFailure(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 4U, 0U, 0U);
    SendInComplete(&device);
    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    SendInComplete(&device);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);

    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    mock.fail_close_enabled = 1U;

    SendSetup(&device, 0x00U, 0x09U, 0U, 0U, 0U);
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_IN;
    event.endpoint_address = 0x80U;

    /* The host has acknowledged STATUS IN: configuration zero is committed. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.control_configuration == 0U);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);
    assert(device.control_stage == 0U);
    /* Failed HAL close is surfaced and the endpoint remains tracked as open. */
    assert(CountOpenEndpoints(&device) == 3U);
}

static void TestConfigurationStatusSubmitFailureRollsBack(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 4U, 0U, 0U);
    SendInComplete(&device);

    mock.fail_transfer_enabled = 1U;
    mock.fail_transfer_endpoint = 0x80U;
    mock.fail_transfer_length = 0U;

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x00U;
    event.setup.bRequest = 0x09U;
    event.setup.wValue = 5U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);

    assert(mock.configuration_count == 2U);
    assert(mock.last_configuration == 0U);
    assert(device.control_configuration == 0U);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);
    assert(device.control_stage == 0U);
    assert(device.control_pending_configuration == 0U);
}

static void TestConfigurationSubmitAndRollbackFailureCanBeRetried(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 4U, 0U, 0U);
    SendInComplete(&device);

    /* Prepare configuration 5, but fail its STATUS IN submission. */
    mock.fail_transfer_enabled = 1U;
    mock.fail_transfer_endpoint = 0x80U;
    mock.fail_transfer_length = 0U;
    mock.fail_configuration_enabled = 1U;
    mock.fail_configuration_value = 0U;

    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x00U;
    event.setup.bRequest = 0x09U;
    event.setup.wValue = 5U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);

    /* Failed rollback must retain the transaction for a later retry. */
    assert(device.control_stage == 7U);
    assert(device.control_pending_configuration == 5U);
    assert(device.control_configuration == 0U);
    assert(mock.configuration_count == 2U);
    assert(mock.last_configuration == 0U);

    /* A new SETUP retries rollback before handling the new request. */
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x80U;
    event.setup.bRequest = 0x08U;
    event.setup.wLength = 1U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    assert(mock.configuration_count == 3U);
    assert(mock.last_configuration == 0U);
    assert(device.control_configuration == 0U);
    assert(device.control_pending_configuration == 0U);
    assert(device.control_stage == 1U); /* GET_CONFIGURATION DATA IN */
}

static void TestInvalidConfigurationStalls(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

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
    SendBusReset(&device);

    /* EP0 exists in the DEFAULT state and supports GET_STATUS. */
    SendSetup(&device, 0x82U, 0x00U, 0U, 0x0080U, 2U);
    assert(mock.last_endpoint == 0x80U);
    assert(mock.last_length == 2U);
    assert(mock.last_buffer != NULL);
    assert(mock.last_buffer[0] == 0U && mock.last_buffer[1] == 0U);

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

static void TestControlInZlpForPacketAlignedShortResponse(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    SendSetup(&device, 0x80U, 0x06U, 0x0200U, 0U, 200U);
    assert(mock.transfer_count == 1U);
    assert(mock.transfer_lengths[0] == 128U);
    assert(mock.transfer_endpoints[0] == 0x80U);

    SendInComplete(&device);
    assert(mock.transfer_count == 2U);
    assert(mock.transfer_lengths[1] == 0U);
    assert(mock.transfer_endpoints[1] == 0x80U);

    SendInComplete(&device);
    assert(mock.transfer_count == 3U);
    assert(mock.transfer_lengths[2] == 0U);
    assert(mock.transfer_endpoints[2] == 0x00U);
}

static void TestControlInNoZlpForNonAlignedOrHostLimitedResponse(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    /* 130 bytes are transferred over multiple packets without a ZLP. */
    SendSetup(&device, 0x80U, 0x06U, 0x0300U, 0U, 200U);
    assert(mock.transfer_count == 1U);
    assert(mock.transfer_lengths[0] == 130U);
    SendInComplete(&device);
    assert(mock.transfer_count == 2U);
    assert(mock.transfer_endpoints[1] == 0x00U);
    assert(mock.transfer_lengths[1] == 0U);

    /* Host asks for exactly 64 bytes: no terminating ZLP is required. */
    SendSetup(&device, 0x80U, 0x06U, 0x0200U, 0U, 64U);
    assert(mock.transfer_count == 3U);
    assert(mock.transfer_lengths[2] == 64U);
    SendInComplete(&device);
    assert(mock.transfer_count == 4U);
    assert(mock.transfer_endpoints[3] == 0x00U);
}


static void TestControlOutDataStage(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;
    uint16_t i;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    SendSetup(&device, 0x40U, 0x55U, 0x1234U, 0x0001U, 8U);
    assert(mock.last_endpoint == 0x00U);
    assert(mock.last_buffer == mock.out_data);
    assert(mock.last_length == 8U);
    assert(mock.out_complete_count == 0U);

    for (i = 0U; i < 5U; i++)
    {
        mock.out_data[i] = (uint8_t)(0xA0U + i);
    }

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x00U;
    event.data_length = 5U; /* A short OUT data stage is valid. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.out_complete_count == 1U);
    assert(mock.out_complete_length == 5U);
    assert(mock.last_endpoint == 0x80U);
    assert(mock.last_length == 0U); /* STATUS IN ZLP. */

    SendInComplete(&device);
    assert(device.control_stage == 0U);
}

static void TestControlOutRejectsOversizedCompletion(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x40U, 0x56U, 0U, 0U, 4U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x00U;
    event.data_length = 5U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_UNSUPPORTED);
    assert(mock.out_complete_count == 0U);
    assert(mock.stall_count >= 2U);
}


static void TestNewSetupCancelsPendingOutTransfer(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    SendSetup(&device, 0x40U, 0x60U, 0U, 0U, 8U);
    assert(device.control_out_buffer == mock.out_data);

    SendSetup(&device, 0x80U, 0x06U, 0x0100U, 0U, 18U);
    assert(mock.out_cancel_count == 1U);
    assert(mock.cancel_count >= 4U); /* two endpoints on reset + new SETUP */
    assert(device.control_out_buffer == NULL);
    assert(device.control_stage == 1U); /* DATA_IN for descriptor */
    assert(mock.last_endpoint == 0x80U);
}

static void TestNewSetupStopsWhenClearStallFails(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event = {0};
    uint8_t transfers_before;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    transfers_before = mock.transfer_count;
    mock.fail_clear_stall_enabled = 1U;
    mock.fail_clear_stall_endpoint = 0x00U;
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x80U;
    event.setup.bRequest = 0x06U;
    event.setup.wValue = 0x0100U;
    event.setup.wLength = 18U;

    /* Do not process the new request if either EP0 direction stays stalled. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(mock.clear_stall_count == 1U);
    assert(mock.transfer_count == transfers_before);
    assert(device.control_stage == 0U); /* IDLE */

    /* A later SETUP retries both clear-stall operations and proceeds. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.clear_stall_count == 3U);
    assert(mock.transfer_count == (uint8_t)(transfers_before + 1U));
    assert(device.control_stage == 1U); /* DATA_IN */
}

static void TestPendingOutCancellationFailureCanBeRetried(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x40U, 0x63U, 0U, 0U, 8U);
    assert(device.control_out_buffer == mock.out_data);

    mock.fail_cancel_enabled = 1U;
    mock.fail_cancel_endpoint = 0x00U;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x80U;
    event.setup.bRequest = 0x06U;
    event.setup.wValue = 0x0100U;
    event.setup.wLength = 18U;

    /* Failed cancellation must not release the application-owned buffer. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(mock.out_cancel_count == 0U);
    assert(device.control_out_buffer == mock.out_data);
    assert(device.control_stage == 3U); /* DATA_OUT remains pending. */

    /* The next SETUP retries cancellation and can then proceed safely. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.out_cancel_count == 1U);
    assert(device.control_out_buffer == NULL);
    assert(device.control_stage == 1U); /* DATA_IN for device descriptor */
}

static void TestBusResetCancelsPendingOutTransfer(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x40U, 0x61U, 0U, 0U, 8U);
    SendBusReset(&device);

    assert(mock.out_cancel_count == 1U);
    assert(device.control_out_buffer == NULL);
    assert(device.control_stage == 0U);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
}

static void TestBusResetRetriesPendingOutCancellation(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetDescriptor;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 9U, 0U, 0U);
    SendInComplete(&device);
    SendSetup(&device, 0x40U, 0x65U, 0U, 0U, 8U);
    assert(device.control_out_buffer == mock.out_data);

    device.remote_wakeup_enabled = 1U;
    mock.fail_cancel_enabled = 1U;
    mock.fail_cancel_endpoint = 0x00U;

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;

    /* Logical USB state resets immediately, but the DMA buffer stays owned. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(device.speed == USB_SPEED_FULL);
    assert(device.address == 0U);
    assert(device.remote_wakeup_enabled == 0U);
    assert(device.control_out_buffer == mock.out_data);
    assert(device.control_stage == 3U); /* DATA_OUT is retained for retry. */
    assert(device.bus_reset_pending != 0U);

    /*
     * The next SETUP first retries reset recovery, then is handled normally.
     * The application buffer is released only after EP0 cancellation succeeds.
     */
    SendSetup(&device, 0x80U, 0x06U, 0x0100U, 0U, 18U);
    assert(device.bus_reset_pending == 0U);
    assert(device.control_out_buffer == NULL);
    assert(mock.out_cancel_count == 1U);
    assert(device.control_stage == 1U); /* Device descriptor DATA_IN. */
    assert(CountOpenEndpoints(&device) == 2U);
}

static void TestBusResetCancelsPendingNonControlTransfers(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;
    uint8_t buffer[16] = {0U};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
    assert(CountOpenEndpoints(&device) == 3U);

    /* A failed cancellation must retain the endpoint record for retry. */
    mock.fail_cancel_enabled = 1U;
    mock.fail_cancel_endpoint = 0x01U;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;

    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.bus_reset_pending != 0U);
    assert(CountOpenEndpoints(&device) == 3U);
    assert(device.endpoints[2].is_open != 0U ||
           device.endpoints[0].address == 0x01U ||
           device.endpoints[1].address == 0x01U);

    /*
     * The controller's endpoint state is not usable while reset recovery is
     * pending, even though the software endpoint record is retained.
     */
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_BUSY);
    assert(mock.transfer_count == 1U);
    assert(USB_Endpoint_Open(&device, 0x02U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_BUSY);
    assert(CountOpenEndpoints(&device) == 3U);

    /*
     * A subsequent event retries reset recovery. The non-control transfer is
     * cancelled before its endpoint record is discarded and EP0 is reopened.
     */
    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.bus_reset_pending == 0U);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    assert(CountOpenEndpoints(&device) == 2U);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_INVALID_PARAM);
}

static void TestBusResetRetriesConfigurationRollback(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x00U, 0x05U, 7U, 0U, 0U);
    SendInComplete(&device);
    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    assert(device.control_stage == 7U);
    assert(device.control_pending_configuration == 5U);

    mock.fail_configuration_enabled = 1U;
    mock.fail_configuration_value = 0U;

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;

    /*
     * Reset must roll back to configuration zero, not the old configured
     * value. A failed rollback leaves the transaction intact for retry.
     */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.control_pending_configuration == 5U);
    assert(device.control_stage == 7U);
    assert(device.bus_reset_pending != 0U);
    assert(mock.last_configuration == 0U);

    /* Retry recovery on the next reset event. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.control_pending_configuration == 0U);
    assert(device.control_stage == 0U);
    assert(device.bus_reset_pending == 0U);
    assert(mock.configuration_count == 3U);
    assert(mock.last_configuration == 0U);
    assert(CountOpenEndpoints(&device) == 2U);
}

static void TestControlErrorAbortsAndStalls(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device, 0x40U, 0x62U, 0U, 0U, 8U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_ERROR;
    event.error = USB_STATUS_TIMEOUT;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_TIMEOUT);
    assert(mock.out_cancel_count == 1U);
    assert(device.control_out_buffer == NULL);
    assert(device.control_stage == 0U);
    assert(mock.last_stalled_endpoint == 0x80U);
}

static void TestBusResetClearsDeviceAndEndpointState(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    SendSetup(&device, 0x00U, 0x05U, 11U, 0U, 0U);
    SendInComplete(&device);
    /* Match the bConfigurationValue in g_configuration_descriptor. */
    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    SendInComplete(&device);

    device.remote_wakeup_enabled = 1U;
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);
    assert(device.address == 11U);
    assert(CountOpenEndpoints(&device) == 2U);

    SendBusReset(&device);

    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.remote_wakeup_enabled == 0U);
    assert(CountOpenEndpoints(&device) == 2U);
    assert(device.endpoints[0].is_open != 0U);
    assert(device.endpoints[1].is_open != 0U);
    assert((device.endpoints[0].address == 0x00U) ||
           (device.endpoints[0].address == 0x80U));
    assert((device.endpoints[1].address == 0x00U) ||
           (device.endpoints[1].address == 0x80U));
    assert(device.endpoints[0].address != device.endpoints[1].address);
}

static void TestIndependentDeviceInstances(void)
{
    MockUsb_t mock_a = {0};
    MockUsb_t mock_b = {0};
    USB_Device_t device_a;
    USB_Device_t device_b;
    USB_DeviceConfig_t config_a = {0};
    USB_DeviceConfig_t config_b = {0};

    config_a.hal = &g_mock_hal;
    config_a.hal_context = &mock_a;
    config_b.hal = &g_mock_hal;
    config_b.hal_context = &mock_b;

    assert(USB_Device_Init(&device_a, &config_a) == USB_STATUS_OK);
    assert(USB_Device_Init(&device_b, &config_b) == USB_STATUS_OK);
    SendBusReset(&device_a);
    SendBusReset(&device_b);

    SendSetup(&device_a, 0x00U, 0x05U, 5U, 0U, 0U);
    SendSetup(&device_b, 0x00U, 0x05U, 9U, 0U, 0U);

    SendInComplete(&device_b);
    assert(device_b.address == 9U);
    assert(device_b.state == USB_DEVICE_STATE_ADDRESSED);
    assert(device_a.address == 0U);
    assert(device_a.state == USB_DEVICE_STATE_DEFAULT);

    SendInComplete(&device_a);
    assert(device_a.address == 5U);
    assert(device_a.state == USB_DEVICE_STATE_ADDRESSED);
    assert(device_b.address == 9U);
}

static void TestEndpointCancelFailureBlocksOperationsUntilRetry(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event = {0};
    uint8_t buffer[8] = {0U};
    uint8_t class_events_before;
    uint8_t cancel_count_before;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);

    /* Failed cancellation must retain ownership and block new operations. */
    cancel_count_before = mock.cancel_count;
    mock.fail_cancel_enabled = 1U;
    mock.fail_cancel_endpoint = 0x01U;
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_ERROR);
    assert(device.endpoints[2].is_open != 0U);
    assert(device.endpoints[2].closing != 0U);
    assert(mock.close_count == 0U);

    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Stall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_ClearStall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_BUSY);

    /* Completion must not be delivered while cancellation is unresolved. */
    class_events_before = mock.class_event_count;
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x01U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.class_event_count == class_events_before);

    /* Retry cancellation; only then may the hardware endpoint be closed. */
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_OK);
    assert(mock.cancel_count == (uint8_t)(cancel_count_before + 2U));
    assert(mock.close_count == 1U);
    assert(device.endpoints[2].is_open == 0U);
    assert(device.endpoints[2].closing == 0U);

    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
}

static void TestEndpointCloseFailureBlocksReuseUntilRetry(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;
    uint8_t buffer[8] = {0U};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);

    mock.fail_close_enabled = 1U;
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_ERROR);
    assert(device.endpoints[2].is_open != 0U);
    assert(device.endpoints[2].closing != 0U);

    /* Hardware close is pending: do not allow reuse or endpoint operations. */
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Stall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_ClearStall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_BUSY);

    /* A late completion must not be forwarded while close is pending. */
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x01U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    mock.fail_close_enabled = 0U;
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_OK);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
}

static void TestBusResetRetriesEndpointCloseFailure(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);

    /*
     * First close fails, leaving the endpoint registered and unavailable.
     * A physical bus reset must not discard that record until HAL close
     * subsequently succeeds.
     */
    mock.fail_close_enabled = 1U;
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_ERROR);
    assert(device.endpoints[2].closing != 0U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.bus_reset_pending != 0U);
    assert(CountOpenEndpoints(&device) == 3U);
    assert(device.endpoints[2].is_open != 0U);
    assert(device.endpoints[2].closing != 0U);
    assert(mock.close_count == 2U);

    /* Recovery retries close before clearing the endpoint registry. */
    mock.fail_close_enabled = 0U;
    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.bus_reset_pending == 0U);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    assert(CountOpenEndpoints(&device) == 2U);
    assert(mock.close_count == 3U);

    event.type = USB_EVENT_RESUME;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);

    /* The endpoint address can be safely reused after recovery completes. */
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
}

static void TestClosedEndpointCompletionIsIgnored(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;
    uint8_t buffer[8] = {0U};
    uint8_t events_before;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
    assert(USB_Endpoint_Close(&device, 0x01U) == USB_STATUS_OK);

    events_before = mock.class_event_count;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = 0x01U;
    event.data_length = sizeof(buffer);

    /* A late completion for a closed endpoint must not reach the class. */
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.class_event_count == events_before);

    /* An open endpoint completion remains visible to the class driver. */
    assert(USB_Endpoint_Open(&device, 0x81U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    event.type = USB_EVENT_DATA_IN;
    event.endpoint_address = 0x81U;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(mock.class_event_count == (uint8_t)(events_before + 1U));
}

static void TestClassEventFailureIsNotHiddenByUnsupportedControlRequest(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event = {0};
    uint8_t class_events_before;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    class_events_before = mock.class_event_count;

    /*
     * An unsupported standard request is stalled by the control layer.
     * The class callback still observes the SETUP event, and its own failure
     * must be returned rather than masked by USB_STATUS_UNSUPPORTED.
     */
    event.type = USB_EVENT_SETUP;
    event.setup.bmRequestType = 0x00U;
    event.setup.bRequest = 0x7FU; /* Unsupported standard request. */
    mock.class_event_status = USB_STATUS_ERROR;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(mock.class_event_count == (uint8_t)(class_events_before + 1U));

    /*
     * When the class callback succeeds, preserve UNSUPPORTED so the caller
     * still knows the control request was not handled.
     */
    mock.class_event_status = USB_STATUS_OK;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_UNSUPPORTED);
    assert(mock.class_event_count == (uint8_t)(class_events_before + 2U));
}

static void TestEndpointOpenRejectsInvalidTypePairings(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    uint8_t open_count_before;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    open_count_before = mock.open_count;

    /* EP0 is reserved for control transfers in both directions. */
    assert(USB_Endpoint_Open(&device, 0x00U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_INVALID_PARAM);
    assert(USB_Endpoint_Open(&device, 0x80U, USB_ENDPOINT_INTERRUPT,
                             64U, 0U) == USB_STATUS_INVALID_PARAM);

    /* Non-zero endpoint numbers cannot use the control transfer type. */
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_CONTROL,
                             64U, 0U) == USB_STATUS_INVALID_PARAM);

    /* Reject enum values outside the public endpoint-type definition. */
    assert(USB_Endpoint_Open(&device, 0x02U,
                             (USB_EndpointType_t)0xFFU,
                             64U, 0U) == USB_STATUS_INVALID_PARAM);

    /* Invalid requests must be rejected before reaching the HAL. */
    assert(mock.open_count == open_count_before);
    assert(CountOpenEndpoints(&device) == 2U);
}

static void TestEndpointTransferRespectsHaltAndSuspend(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;
    uint8_t buffer[8] = {0U};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);

    /* Normal transfers are accepted while the endpoint is active. */
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
    assert(mock.transfer_count == 1U);

    /* A halted endpoint must not accept another transfer. */
    assert(USB_Endpoint_Stall(&device, 0x01U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_BUSY);
    assert(mock.transfer_count == 1U);

    /* CLEAR_FEATURE/clear-stall restores transfer eligibility. */
    assert(USB_Endpoint_ClearStall(&device, 0x01U) == USB_STATUS_OK);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
    assert(mock.transfer_count == 2U);

    /* All endpoints are quiescent while the device is suspended. */
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_BUSY);
    assert(mock.transfer_count == 2U);

    /* Resume restores the pre-suspend protocol state and transfers work. */
    event.type = USB_EVENT_RESUME;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(USB_Endpoint_Transfer(&device, 0x01U, buffer,
                                 sizeof(buffer)) == USB_STATUS_OK);
    assert(mock.transfer_count == 3U);
}

static void TestSuspendResumeRestoresAddressedAndConfiguredStates(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    SendBusReset(&device);

    /* Addressed state must survive a complete suspend/resume cycle. */
    SendSetup(&device, 0x00U, 0x05U, 9U, 0U, 0U);
    SendInComplete(&device);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);

    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    event.type = USB_EVENT_RESUME;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_ADDRESSED);

    /* Configured state must also be restored, not downgraded to ADDRESSED. */
    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    SendInComplete(&device);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);

    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    event.type = USB_EVENT_RESUME;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);
}

static void TestDeviceStartRetriesAfterConnectFailure(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_DETACHED);
    assert(device.started == 0U);

    /* A failed HAL connect must not publish an attached/started device. */
    mock.fail_connect_enabled = 1U;
    assert(USB_Device_Start(&device) == USB_STATUS_ERROR);
    assert(mock.connect_count == 1U);
    assert(device.started == 0U);
    assert(device.state == USB_DEVICE_STATE_DETACHED);

    /* The caller can retry Start once the HAL is ready. */
    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    assert(mock.connect_count == 2U);
    assert(device.started != 0U);
    assert(device.state == USB_DEVICE_STATE_ATTACHED);

    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(device.initialized == 0U);
    assert(mock.disconnect_count == 1U);
    assert(mock.hal_deinit_count == 1U);
}

static void TestDeviceStopCleansUpEndpointsAndDrivers(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(mock.class_init_count == 1U);
    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);

    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(mock.disconnect_count == 1U);
    assert(mock.class_deinit_count == 1U);
    assert(mock.hal_deinit_count == 1U);
    assert(device.initialized == 0U);
    assert(device.started == 0U);
    assert(CountOpenEndpoints(&device) == 0U);
}

static void TestDeviceStopReinitAndRestartStartsClean(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;
    config.get_descriptor = Mock_GetConfigurationDescriptor;
    config.configuration_count = 1U;
    config.set_configuration = Mock_SetConfiguration;
    config.configuration_context = &mock;

    /* Start a device and move it into a non-default configured state. */
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(mock.class_init_count == 1U);
    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    assert(device.state == USB_DEVICE_STATE_ATTACHED);
    SendBusReset(&device);

    SendSetup(&device, 0x00U, 0x05U, 9U, 0U, 0U);
    SendInComplete(&device);
    SendSetup(&device, 0x00U, 0x09U, 5U, 0U, 0U);
    SendInComplete(&device);
    assert(device.state == USB_DEVICE_STATE_CONFIGURED);
    assert(device.address == 9U);
    assert(device.control_configuration == 5U);

    device.remote_wakeup_enabled = 1U;
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    assert(CountOpenEndpoints(&device) == 3U);

    /* Stop must release every endpoint and deinitialize both drivers. */
    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(device.initialized == 0U);
    assert(device.started == 0U);
    assert(device.state == USB_DEVICE_STATE_DETACHED);
    assert(device.speed == USB_SPEED_UNKNOWN);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.remote_wakeup_enabled == 0U);
    assert(device.bus_reset_pending == 0U);
    assert(CountOpenEndpoints(&device) == 0U);
    assert(mock.disconnect_count == 1U);
    assert(mock.class_deinit_count == 1U);
    assert(mock.hal_deinit_count == 1U);

    /* Start is invalid until the stopped device is initialized again. */
    assert(USB_Device_Start(&device) == USB_STATUS_NOT_INITIALIZED);

    /*
     * Reinitialization of the same object must not retain protocol state,
     * endpoint records, or the previous class-driver lifecycle.
     */
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(mock.class_init_count == 2U);
    assert(device.state == USB_DEVICE_STATE_DETACHED);
    assert(device.speed == USB_SPEED_UNKNOWN);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.remote_wakeup_enabled == 0U);
    assert(device.state_before_suspend == USB_DEVICE_STATE_DETACHED);
    assert(device.bus_reset_pending == 0U);
    assert(CountOpenEndpoints(&device) == 0U);

    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    assert(device.started != 0U);
    assert(device.state == USB_DEVICE_STATE_ATTACHED);
    assert(CountOpenEndpoints(&device) == 0U);

    /* A fresh bus reset recreates only the two control endpoints. */
    SendBusReset(&device);
    assert(device.state == USB_DEVICE_STATE_DEFAULT);
    assert(device.address == 0U);
    assert(device.control_configuration == 0U);
    assert(device.speed == USB_SPEED_FULL);
    assert(CountOpenEndpoints(&device) == 2U);

    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(mock.disconnect_count == 2U);
    assert(mock.class_deinit_count == 2U);
    assert(mock.hal_deinit_count == 2U);
}


static void TestDeviceStopRetriesAfterTransferCancelFailure(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;
    config.control_out_prepare = Mock_ControlOutPrepare;
    config.control_out_complete = Mock_ControlOutComplete;
    config.control_out_context = &mock;
    config.control_out_cancel = Mock_ControlOutCancel;

    uint8_t endpoint_buffer[8] = {0U};
    uint8_t transfer_count_before;
    uint8_t stall_count_before;
    uint8_t clear_stall_count_before;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);
    SendSetup(&device, 0x40U, 0x64U, 0U, 0U, 8U);

    mock.fail_cancel_enabled = 1U;
    mock.fail_cancel_endpoint = 0x00U;

    assert(USB_Device_Stop(&device) == USB_STATUS_ERROR);
    assert(device.initialized != 0U);
    assert(device.started == 0U);
    assert(USB_Device_Start(&device) == USB_STATUS_BUSY);

    /*
     * Stop has disconnected the device but control-transfer cancellation
     * failed before endpoint teardown. No endpoint API may touch the HAL or
     * create new resources until Stop() has completed.
     */
    transfer_count_before = mock.transfer_count;
    stall_count_before = mock.stall_count;
    clear_stall_count_before = mock.clear_stall_count;
    assert(USB_Endpoint_Open(&device, 0x02U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Transfer(&device, 0x01U, endpoint_buffer,
                                 sizeof(endpoint_buffer)) == USB_STATUS_BUSY);
    assert(USB_Endpoint_Stall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(USB_Endpoint_ClearStall(&device, 0x01U) == USB_STATUS_BUSY);
    assert(mock.transfer_count == transfer_count_before);
    assert(mock.stall_count == stall_count_before);
    assert(mock.clear_stall_count == clear_stall_count_before);
    assert(CountOpenEndpoints(&device) == 3U);

    /*
     * A queued completion after disconnect must not reach EP0 or the class
     * driver while Stop() is waiting to cancel the transfer.
     */
    {
        USB_Event_t event = {0};
        uint8_t class_event_count = mock.class_event_count;

        event.type = USB_EVENT_DATA_OUT;
        event.endpoint_address = 0x00U;
        event.data = mock.out_data;
        event.data_length = 8U;
        assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_BUSY);
        assert(mock.class_event_count == class_event_count);
        assert(device.control_out_buffer == mock.out_data);
    }

    assert(device.control_out_buffer == mock.out_data);
    assert(mock.out_cancel_count == 0U);
    assert(mock.class_deinit_count == 0U);
    assert(mock.hal_deinit_count == 0U);
    assert(mock.disconnect_count == 1U);

    /* Retry after the HAL can successfully cancel the active transfer. */
    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(device.initialized == 0U);
    assert(device.control_out_buffer == NULL);
    assert(mock.out_cancel_count == 1U);
    assert(mock.class_deinit_count == 1U);
    assert(mock.hal_deinit_count == 1U);
    assert(mock.disconnect_count == 1U);
}

static void TestDeviceStopRetriesAfterEndpointCloseFailure(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    config.class_driver = &g_mock_class;
    config.class_context = &mock;

    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);
    assert(USB_Device_Start(&device) == USB_STATUS_OK);
    SendBusReset(&device);
    assert(USB_Endpoint_Open(&device, 0x01U, USB_ENDPOINT_BULK,
                             64U, 0U) == USB_STATUS_OK);

    mock.fail_close_enabled = 1U;
    assert(USB_Device_Stop(&device) == USB_STATUS_ERROR);
    assert(device.initialized != 0U);
    assert(device.started == 0U);
    assert(USB_Device_Start(&device) == USB_STATUS_BUSY);
    assert(CountOpenEndpoints(&device) == 3U);
    assert(mock.class_deinit_count == 0U);
    assert(mock.hal_deinit_count == 0U);

    mock.fail_close_enabled = 0U;
    assert(USB_Device_Stop(&device) == USB_STATUS_OK);
    assert(device.initialized == 0U);
    assert(CountOpenEndpoints(&device) == 0U);
    assert(mock.class_deinit_count == 1U);
    assert(mock.hal_deinit_count == 1U);
    assert(mock.disconnect_count == 1U);
}

static void TestEp0OpenFailureRollbackCanBeRetried(void)
{
    MockUsb_t mock = {0};
    USB_Device_t device;
    USB_DeviceConfig_t config = {0};
    USB_Event_t event;

    config.hal = &g_mock_hal;
    config.hal_context = &mock;
    assert(USB_Device_Init(&device, &config) == USB_STATUS_OK);

    /* EP0 IN open fails, then rollback of the already-open EP0 OUT fails. */
    mock.fail_open_enabled = 1U;
    mock.fail_open_endpoint = 0x80U;
    mock.fail_close_enabled = 1U;

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_BUS_RESET;
    event.speed = USB_SPEED_FULL;

    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_ERROR);
    assert(device.bus_reset_pending != 0U);
    assert(CountOpenEndpoints(&device) == 1U);
    assert(device.endpoints[0].address == 0x00U);
    assert(device.endpoints[0].closing != 0U);
    assert(mock.close_count == 1U);

    /*
     * A later event retries reset recovery. Control initialization must first
     * finish closing the retained EP0 OUT record before opening the EP0 pair.
     */
    mock.fail_open_enabled = 0U;
    mock.fail_close_enabled = 0U;
    event.type = USB_EVENT_SUSPEND;
    assert(USB_Device_OnEvent(&device, &event) == USB_STATUS_OK);

    assert(device.bus_reset_pending == 0U);
    assert(device.state == USB_DEVICE_STATE_SUSPENDED);
    assert(CountOpenEndpoints(&device) == 2U);
    assert(device.endpoints[0].is_open != 0U);
    assert(device.endpoints[0].address == 0x00U);
    assert(device.endpoints[0].closing == 0U);
    assert(device.endpoints[1].is_open != 0U);
    assert(device.endpoints[1].address == 0x80U);
    assert(mock.close_count == 2U);
}

static USB_Status_t Mock_ControlInPrepare(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t **buffer, uint16_t *length)
{
    static const uint8_t response[7]={0x00U,0xC2U,0x01U,0x00U,0U,0U,8U};
    (void)context;
    if ((setup->bmRequestType!=0xA1U) || (setup->bRequest!=0x21U))
        return USB_STATUS_UNSUPPORTED;
    *buffer=response;
    *length=(uint16_t)sizeof(response);
    return USB_STATUS_OK;
}

static void TestClassControlInDataStage(void)
{
    MockUsb_t mock={0};
    USB_Device_t device;
    USB_DeviceConfig_t config={0};
    config.hal=&g_mock_hal;
    config.hal_context=&mock;
    config.control_in_prepare=Mock_ControlInPrepare;

    assert(USB_Device_Init(&device,&config)==USB_STATUS_OK);
    SendBusReset(&device);
    SendSetup(&device,0xA1U,0x21U,0U,0U,7U);
    assert(mock.last_endpoint==0x80U);
    assert(mock.last_length==7U);
    assert(mock.last_buffer!=NULL);
    assert(mock.last_buffer[0]==0x00U && mock.last_buffer[1]==0xC2U);
    assert(mock.last_buffer[2]==0x01U && mock.last_buffer[6]==8U);
    SendInComplete(&device);
    /* Control-IN completes with a zero-length STATUS OUT stage. */
    assert(device.control_stage==5U);
    {
        USB_Event_t event={0};
        event.type=USB_EVENT_DATA_OUT;
        event.endpoint_address=0x00U;
        event.data_length=0U;
        assert(USB_Device_OnEvent(&device,&event)==USB_STATUS_OK);
    }
    assert(device.control_stage==0U);
}

int main(void)
{
    TestClassControlInDataStage();
    TestSetAddressAndConfiguration();
    TestConfigurationRollbackFailureCanBeRetried();
    TestConfigurationCommitSurvivesEndpointCloseFailure();
    TestConfigurationStatusSubmitFailureRollsBack();
    TestConfigurationSubmitAndRollbackFailureCanBeRetried();
    TestInvalidConfigurationStalls();
    TestGetDescriptorAndStatusStages();
    TestControlInZlpForPacketAlignedShortResponse();
    TestControlInNoZlpForNonAlignedOrHostLimitedResponse();
    TestControlOutDataStage();
    TestControlOutRejectsOversizedCompletion();
    TestNewSetupCancelsPendingOutTransfer();
    TestNewSetupStopsWhenClearStallFails();
    TestPendingOutCancellationFailureCanBeRetried();
    TestBusResetCancelsPendingOutTransfer();
    TestBusResetRetriesPendingOutCancellation();
    TestBusResetCancelsPendingNonControlTransfers();
    TestBusResetRetriesConfigurationRollback();
    TestControlErrorAbortsAndStalls();
    TestBusResetClearsDeviceAndEndpointState();
    TestIndependentDeviceInstances();
    TestClassEventFailureIsNotHiddenByUnsupportedControlRequest();
    TestEndpointOpenRejectsInvalidTypePairings();
    TestEndpointTransferRespectsHaltAndSuspend();
    TestSuspendResumeRestoresAddressedAndConfiguredStates();
    TestClosedEndpointCompletionIsIgnored();
    TestEndpointCancelFailureBlocksOperationsUntilRetry();
    TestEndpointCloseFailureBlocksReuseUntilRetry();
    TestBusResetRetriesEndpointCloseFailure();
    TestDeviceStartRetriesAfterConnectFailure();
    TestDeviceStopCleansUpEndpointsAndDrivers();
    TestDeviceStopReinitAndRestartStartsClean();
    TestDeviceStopRetriesAfterTransferCancelFailure();
    TestDeviceStopRetriesAfterEndpointCloseFailure();
    TestEp0OpenFailureRollbackCanBeRetried();
    puts("usb control host tests: PASS");
    return 0;
}
