#ifndef USB_COMMAND_H
#define USB_COMMAND_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USB_COMMAND_PROTOCOL_VERSION 1U
#define USB_COMMAND_SOF0 0xA5U
#define USB_COMMAND_SOF1 0x5AU
#define USB_COMMAND_MAX_PAYLOAD 256U
#define USB_COMMAND_RESPONSE_BIT 0x80U
#define USB_COMMAND_FRAME_OVERHEAD 9U
#define USB_COMMAND_MAX_FRAME_SIZE (USB_COMMAND_MAX_PAYLOAD + USB_COMMAND_FRAME_OVERHEAD)

typedef enum
{
    USB_COMMAND_INFO = 0x01U,
    USB_COMMAND_TARGET_INFO = 0x02U,
    USB_COMMAND_ERASE = 0x10U,
    USB_COMMAND_PROGRAM = 0x11U,
    USB_COMMAND_VERIFY = 0x12U,
    USB_COMMAND_RESET_TARGET = 0x13U
} USB_CommandOpcode_t;

typedef enum
{
    USB_COMMAND_STATUS_OK = 0U,
    USB_COMMAND_STATUS_INVALID_COMMAND = 1U,
    USB_COMMAND_STATUS_INVALID_LENGTH = 2U,
    USB_COMMAND_STATUS_INVALID_ARGUMENT = 3U,
    USB_COMMAND_STATUS_BUSY = 4U,
    USB_COMMAND_STATUS_NOT_READY = 5U,
    USB_COMMAND_STATUS_OPERATION_FAILED = 6U,
    USB_COMMAND_STATUS_INTERNAL_ERROR = 7U
} USB_CommandStatus_t;

typedef USB_CommandStatus_t (*USB_CommandDispatch_t)(
    void *context, uint8_t opcode, const uint8_t *request,
    uint16_t request_length, uint8_t *response,
    uint16_t response_capacity, uint16_t *response_length);

typedef void (*USB_CommandTransmit_t)(
    void *context, const uint8_t *data, uint16_t length);

typedef struct
{
    USB_CommandDispatch_t dispatch;
    USB_CommandTransmit_t transmit;
    void *context;
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t frame_length;
    uint16_t expected_length;
    uint8_t sync_state;
    uint32_t frames_received;
    uint32_t frames_rejected;
} USB_CommandParser_t;

void USB_Command_Init(USB_CommandParser_t *parser,
                      USB_CommandDispatch_t dispatch,
                      USB_CommandTransmit_t transmit,
                      void *context);
void USB_Command_Feed(USB_CommandParser_t *parser,
                      const uint8_t *data, uint16_t length);
uint16_t USB_Command_Encode(uint8_t sequence, uint8_t opcode,
                            const uint8_t *payload, uint16_t payload_length,
                            uint8_t *frame, uint16_t capacity);

#ifdef __cplusplus
}
#endif
#endif
