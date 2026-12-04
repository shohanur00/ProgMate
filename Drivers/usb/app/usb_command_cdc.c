#include "usb_command_cdc.h"
#include <stddef.h>
#include <string.h>

static USB_CommandStatus_t USB_CommandCdc_Dispatch(
    void *context, uint8_t opcode, const uint8_t *request,
    uint16_t request_length, uint8_t *response,
    uint16_t response_capacity, uint16_t *response_length)
{
    USB_CommandCdc_t *bridge = (USB_CommandCdc_t *)context;
    if ((bridge == NULL) || (bridge->application_dispatch == NULL))
        return USB_COMMAND_STATUS_NOT_READY;
    return bridge->application_dispatch(
        bridge->application_context, opcode, request, request_length,
        response, response_capacity, response_length);
}

static void USB_CommandCdc_TxEnqueue(
    void *context, const uint8_t *data, uint16_t length)
{
    USB_CommandCdc_t *bridge = (USB_CommandCdc_t *)context;
    uint8_t tail;
    if ((bridge == NULL) || (data == NULL) || (length == 0U) ||
        (length > USB_COMMAND_MAX_FRAME_SIZE))
        return;
    if (bridge->tx_count >= USB_COMMAND_CDC_TX_QUEUE_DEPTH)
    {
        bridge->tx_queue_overflows++;
        return;
    }
    tail = (uint8_t)((bridge->tx_head + bridge->tx_count) %
                     USB_COMMAND_CDC_TX_QUEUE_DEPTH);
    (void)memcpy(bridge->tx_queue[tail].data, data, length);
    bridge->tx_queue[tail].length = length;
    bridge->tx_count++;
    USB_CommandCdc_Poll(bridge);
}

static void USB_CommandCdc_Rx(void *context, const uint8_t *data,
                              uint16_t length)
{
    USB_CommandCdc_t *bridge = (USB_CommandCdc_t *)context;
    if ((bridge == NULL) || (data == NULL) || (length == 0U)) return;
    USB_Command_Feed(&bridge->parser, data, length);
}

static void USB_CommandCdc_TxComplete(void *context, USB_Status_t status)
{
    USB_CommandCdc_t *bridge = (USB_CommandCdc_t *)context;
    if (bridge == NULL) return;
    bridge->tx_in_flight = 0U;
    if (status == USB_STATUS_OK)
    {
        if (bridge->tx_count != 0U)
        {
            bridge->tx_head = (uint8_t)(
                (bridge->tx_head + 1U) % USB_COMMAND_CDC_TX_QUEUE_DEPTH);
            bridge->tx_count--;
        }
    }
    else
    {
        bridge->tx_errors++;
    }
    USB_CommandCdc_Poll(bridge);
}

void USB_CommandCdc_Init(USB_CommandCdc_t *bridge, CDC_ACM_t *cdc,
                         USB_CommandDispatch_t dispatch,
                         void *application_context)
{
    if ((bridge == NULL) || (cdc == NULL)) return;
    (void)memset(bridge, 0, sizeof(*bridge));
    bridge->cdc = cdc;
    bridge->application_dispatch = dispatch;
    bridge->application_context = application_context;
    USB_Command_Init(&bridge->parser, USB_CommandCdc_Dispatch,
                     USB_CommandCdc_TxEnqueue, bridge);
    CDC_ACM_SetIoCallbacks(cdc, USB_CommandCdc_Rx,
                           USB_CommandCdc_TxComplete, bridge);
}

void USB_CommandCdc_Poll(USB_CommandCdc_t *bridge)
{
    USB_Status_t status;
    USB_CommandCdc_TxSlot_t *slot;
    if ((bridge == NULL) || (bridge->cdc == NULL) ||
        (bridge->tx_count == 0U) || (bridge->tx_in_flight != 0U))
        return;
    slot = &bridge->tx_queue[bridge->tx_head];
    status = CDC_ACM_Transmit(bridge->cdc, slot->data, slot->length);
    if (status == USB_STATUS_OK)
        bridge->tx_in_flight = 1U;
    else if (status != USB_STATUS_BUSY &&
             status != USB_STATUS_NOT_INITIALIZED)
        bridge->tx_errors++;
}
