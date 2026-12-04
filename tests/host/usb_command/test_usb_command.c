#include "usb/app/usb_command.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
    uint8_t tx[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t tx_length;
    uint8_t last_opcode;
    uint8_t request[USB_COMMAND_MAX_PAYLOAD];
    uint16_t request_length;
    uint32_t dispatch_count;
} TestContext_t;

static USB_CommandStatus_t Test_Dispatch(
    void *context, uint8_t opcode, const uint8_t *request,
    uint16_t request_length, uint8_t *response,
    uint16_t response_capacity, uint16_t *response_length)
{
    TestContext_t *test = (TestContext_t *)context;
    test->last_opcode = opcode;
    test->request_length = request_length;
    test->dispatch_count++;
    if (request_length != 0U)
        (void)memcpy(test->request, request, request_length);

    if (opcode == USB_COMMAND_INFO)
    {
        static const uint8_t info[] = { 'P', 'M', '0', '1' };
        if (response_capacity < sizeof(info))
            return USB_COMMAND_STATUS_INTERNAL_ERROR;
        (void)memcpy(response, info, sizeof(info));
        *response_length = sizeof(info);
        return USB_COMMAND_STATUS_OK;
    }
    return USB_COMMAND_STATUS_INVALID_COMMAND;
}

static void Test_Transmit(void *context, const uint8_t *data, uint16_t length)
{
    TestContext_t *test = (TestContext_t *)context;
    assert(length <= sizeof(test->tx));
    (void)memcpy(test->tx, data, length);
    test->tx_length = length;
}

static void Test_Init(USB_CommandParser_t *parser, TestContext_t *context)
{
    (void)memset(context, 0, sizeof(*context));
    USB_Command_Init(parser, Test_Dispatch, Test_Transmit, context);
}

static uint16_t Test_MakeFrame(uint8_t sequence, uint8_t opcode,
                               const uint8_t *payload, uint16_t length,
                               uint8_t *frame)
{
    return USB_Command_Encode(sequence, opcode, payload, length,
                              frame, USB_COMMAND_MAX_FRAME_SIZE);
}

static void Test_FragmentedFrame(void)
{
    USB_CommandParser_t parser;
    TestContext_t context;
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    const uint8_t request[] = { 0x11U, 0x22U, 0x33U };
    uint16_t length;

    Test_Init(&parser, &context);
    length = Test_MakeFrame(0x42U, USB_COMMAND_INFO,
                            request, sizeof(request), frame);
    assert(length != 0U);

    USB_Command_Feed(&parser, frame, 3U);
    assert(context.dispatch_count == 0U);
    USB_Command_Feed(&parser, &frame[3], 2U);
    assert(context.dispatch_count == 0U);
    USB_Command_Feed(&parser, &frame[5], (uint16_t)(length - 5U));

    assert(context.dispatch_count == 1U);
    assert(context.last_opcode == USB_COMMAND_INFO);
    assert(context.request_length == sizeof(request));
    assert(memcmp(context.request, request, sizeof(request)) == 0);
    assert(parser.frames_received == 1U);
    assert(parser.frames_rejected == 0U);
    assert(context.tx_length == USB_COMMAND_FRAME_OVERHEAD + 5U);
    assert(context.tx[3] == 0x42U);
    assert(context.tx[4] == (USB_COMMAND_INFO | USB_COMMAND_RESPONSE_BIT));
    assert(context.tx[7] == USB_COMMAND_STATUS_OK);
    assert(memcmp(&context.tx[8], "PM01", 4U) == 0);
}

static void Test_MultipleFramesAndUnknownCommand(void)
{
    USB_CommandParser_t parser;
    TestContext_t context;
    uint8_t frames[2U * USB_COMMAND_MAX_FRAME_SIZE];
    const uint8_t payload = 0x5AU;
    uint16_t first, second;

    Test_Init(&parser, &context);
    first = Test_MakeFrame(1U, USB_COMMAND_INFO, NULL, 0U, frames);
    second = Test_MakeFrame(2U, 0x55U, &payload, 1U, &frames[first]);
    assert(first != 0U && second != 0U);

    USB_Command_Feed(&parser, frames, (uint16_t)(first + second));
    assert(context.dispatch_count == 2U);
    assert(parser.frames_received == 2U);
    assert(context.tx[3] == 2U);
    assert(context.tx[4] == (uint8_t)(0x55U | USB_COMMAND_RESPONSE_BIT));
    assert(context.tx[7] == USB_COMMAND_STATUS_INVALID_COMMAND);
}

static void Test_BadCrcRejected(void)
{
    USB_CommandParser_t parser;
    TestContext_t context;
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t length;

    Test_Init(&parser, &context);
    length = Test_MakeFrame(7U, USB_COMMAND_INFO, NULL, 0U, frame);
    assert(length != 0U);
    frame[length - 1U] ^= 0x01U;
    USB_Command_Feed(&parser, frame, length);

    assert(context.dispatch_count == 0U);
    assert(context.tx_length == 0U);
    assert(parser.frames_rejected == 1U);
}

static void Test_OversizeLengthRejectedAndResync(void)
{
    USB_CommandParser_t parser;
    TestContext_t context;
    uint8_t stream[2U + 5U + USB_COMMAND_MAX_FRAME_SIZE];
    uint8_t valid[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t valid_length;
    uint16_t offset = 0U;

    Test_Init(&parser, &context);
    stream[offset++] = USB_COMMAND_SOF0;
    stream[offset++] = USB_COMMAND_SOF1;
    stream[offset++] = USB_COMMAND_PROTOCOL_VERSION;
    stream[offset++] = 0U;
    stream[offset++] = USB_COMMAND_INFO;
    /* 257 (0x0101), deliberately one byte above the protocol limit. */
    stream[offset++] = 0x01U;
    stream[offset++] = 0x01U;

    valid_length = Test_MakeFrame(9U, USB_COMMAND_INFO, NULL, 0U, valid);
    assert(valid_length != 0U);
    (void)memcpy(&stream[offset], valid, valid_length);
    offset = (uint16_t)(offset + valid_length);

    USB_Command_Feed(&parser, stream, offset);
    assert(parser.frames_rejected == 1U);
    assert(context.dispatch_count == 1U);
    assert(parser.frames_received == 1U);
    assert(context.tx[3] == 9U);
}

static void Test_NoiseAndNullInputs(void)
{
    USB_CommandParser_t parser;
    TestContext_t context;
    const uint8_t noise[] = { 0x00U, 0x7FU, USB_COMMAND_SOF0, 0x00U, 0x11U };

    Test_Init(&parser, &context);
    USB_Command_Feed(NULL, noise, sizeof(noise));
    USB_Command_Feed(&parser, NULL, sizeof(noise));
    USB_Command_Feed(&parser, noise, sizeof(noise));
    assert(context.dispatch_count == 0U);
    assert(parser.frames_received == 0U);
    assert(parser.frames_rejected == 0U);
}

int main(void)
{
    Test_FragmentedFrame();
    Test_MultipleFramesAndUnknownCommand();
    Test_BadCrcRejected();
    Test_OversizeLengthRejectedAndResync();
    Test_NoiseAndNullInputs();
    puts("USB command protocol tests: PASS");
    return 0;
}
