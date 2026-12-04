#include "usb_command.h"
#include <stddef.h>
#include <string.h>

#define USB_COMMAND_HEADER_SIZE 7U
#define USB_COMMAND_CRC_SIZE 2U
#define USB_COMMAND_RESPONSE_PAYLOAD_MAX (USB_COMMAND_MAX_PAYLOAD)

static uint16_t USB_Command_Crc16(const uint8_t *data, uint16_t length)
{
    uint16_t crc = 0xFFFFU;
    uint16_t i;
    uint8_t bit;
    for (i = 0U; i < length; i++)
    {
        crc ^= (uint16_t)data[i] << 8U;
        for (bit = 0U; bit < 8U; bit++)
            crc = ((crc & 0x8000U) != 0U) ?
                (uint16_t)((crc << 1U) ^ 0x1021U) :
                (uint16_t)(crc << 1U);
    }
    return crc;
}

uint16_t USB_Command_Encode(uint8_t sequence, uint8_t opcode,
                            const uint8_t *payload, uint16_t payload_length,
                            uint8_t *frame, uint16_t capacity)
{
    uint16_t total, crc;
    if ((frame == NULL) || ((payload == NULL) && (payload_length != 0U)) ||
        (payload_length > USB_COMMAND_MAX_PAYLOAD))
        return 0U;
    total = (uint16_t)(USB_COMMAND_FRAME_OVERHEAD + payload_length);
    if (capacity < total) return 0U;

    frame[0] = USB_COMMAND_SOF0;
    frame[1] = USB_COMMAND_SOF1;
    frame[2] = USB_COMMAND_PROTOCOL_VERSION;
    frame[3] = sequence;
    frame[4] = opcode;
    frame[5] = (uint8_t)payload_length;
    frame[6] = (uint8_t)(payload_length >> 8U);
    if (payload_length != 0U)
        (void)memcpy(&frame[7], payload, payload_length);
    crc = USB_Command_Crc16(&frame[2], (uint16_t)(5U + payload_length));
    frame[7U + payload_length] = (uint8_t)crc;
    frame[8U + payload_length] = (uint8_t)(crc >> 8U);
    return total;
}

static void USB_Command_ResetFrame(USB_CommandParser_t *parser)
{
    parser->frame_length = 0U;
    parser->expected_length = 0U;
    parser->sync_state = 0U;
}

static void USB_Command_Reject(USB_CommandParser_t *parser)
{
    parser->frames_rejected++;
    USB_Command_ResetFrame(parser);
}

static void USB_Command_Complete(USB_CommandParser_t *parser)
{
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint8_t response_payload[USB_COMMAND_MAX_PAYLOAD];
    uint16_t request_length, response_length = 0U, encoded_length;
    uint16_t received_crc, calculated_crc;
    uint8_t sequence, opcode;
    USB_CommandStatus_t result;

    request_length = (uint16_t)(parser->frame[5] |
        ((uint16_t)parser->frame[6] << 8U));
    received_crc = (uint16_t)(parser->frame[7U + request_length] |
        ((uint16_t)parser->frame[8U + request_length] << 8U));
    calculated_crc = USB_Command_Crc16(&parser->frame[2],
                                       (uint16_t)(5U + request_length));
    if ((parser->frame[2] != USB_COMMAND_PROTOCOL_VERSION) ||
        (received_crc != calculated_crc))
    {
        USB_Command_Reject(parser);
        return;
    }

    sequence = parser->frame[3];
    opcode = parser->frame[4];
    result = (parser->dispatch != NULL) ?
        parser->dispatch(parser->context, opcode, &parser->frame[7],
                         request_length, response, sizeof(response),
                         &response_length) :
        USB_COMMAND_STATUS_NOT_READY;

    if (response_length > (USB_COMMAND_MAX_PAYLOAD - 1U))
    {
        result = USB_COMMAND_STATUS_INTERNAL_ERROR;
        response_length = 0U;
    }
    response_payload[0] = (uint8_t)result;
    if (response_length != 0U)
        (void)memcpy(&response_payload[1], response, response_length);

    encoded_length = USB_Command_Encode(
        sequence, (uint8_t)(opcode | USB_COMMAND_RESPONSE_BIT),
        response_payload, (uint16_t)(response_length + 1U),
        parser->frame, sizeof(parser->frame));
    if ((encoded_length != 0U) && (parser->transmit != NULL))
        parser->transmit(parser->context, parser->frame, encoded_length);

    parser->frames_received++;
    USB_Command_ResetFrame(parser);
}

void USB_Command_Init(USB_CommandParser_t *parser,
                      USB_CommandDispatch_t dispatch,
                      USB_CommandTransmit_t transmit,
                      void *context)
{
    if (parser == NULL) return;
    (void)memset(parser, 0, sizeof(*parser));
    parser->dispatch = dispatch;
    parser->transmit = transmit;
    parser->context = context;
}

void USB_Command_Feed(USB_CommandParser_t *parser,
                      const uint8_t *data, uint16_t length)
{
    uint16_t i;
    if ((parser == NULL) || ((data == NULL) && (length != 0U))) return;

    for (i = 0U; i < length; i++)
    {
        uint8_t byte = data[i];
        if (parser->sync_state == 0U)
        {
            if (byte == USB_COMMAND_SOF0) parser->sync_state = 1U;
            continue;
        }
        if (parser->sync_state == 1U)
        {
            if (byte == USB_COMMAND_SOF1)
            {
                parser->frame[0] = USB_COMMAND_SOF0;
                parser->frame[1] = USB_COMMAND_SOF1;
                parser->frame_length = 2U;
                parser->sync_state = 2U;
            }
            else parser->sync_state = (byte == USB_COMMAND_SOF0) ? 1U : 0U;
            continue;
        }

        if (parser->frame_length >= sizeof(parser->frame))
        {
            USB_Command_Reject(parser);
            continue;
        }
        parser->frame[parser->frame_length++] = byte;

        if (parser->frame_length == USB_COMMAND_HEADER_SIZE)
        {
            uint16_t payload_length = (uint16_t)(parser->frame[5] |
                ((uint16_t)parser->frame[6] << 8U));
            if (payload_length > USB_COMMAND_MAX_PAYLOAD)
            {
                USB_Command_Reject(parser);
                continue;
            }
            parser->expected_length = (uint16_t)(
                USB_COMMAND_FRAME_OVERHEAD + payload_length);
        }
        if ((parser->expected_length != 0U) &&
            (parser->frame_length == parser->expected_length))
            USB_Command_Complete(parser);
    }
}
