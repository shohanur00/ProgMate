#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../../Drivers/usb/app/usb_command.h"

typedef struct
{
    uint8_t tx[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t tx_length;
    uint8_t last_opcode;
    uint8_t last_request[USB_COMMAND_MAX_PAYLOAD];
    uint16_t last_request_length;
    uint8_t dispatch_count;
} TestContext_t;

static USB_CommandStatus_t Dispatch(void *context, uint8_t opcode,
    const uint8_t *request, uint16_t request_length, uint8_t *response,
    uint16_t response_capacity, uint16_t *response_length)
{
    TestContext_t *test=(TestContext_t *)context;
    test->dispatch_count++;
    test->last_opcode=opcode;
    test->last_request_length=request_length;
    if (request_length!=0U)
        (void)memcpy(test->last_request,request,request_length);
    if (opcode!=USB_COMMAND_INFO) return USB_COMMAND_STATUS_INVALID_COMMAND;
    if (response_capacity<2U) return USB_COMMAND_STATUS_INTERNAL_ERROR;
    response[0]=0x50U;
    response[1]=0x4DU;
    *response_length=2U;
    return USB_COMMAND_STATUS_OK;
}

static void Transmit(void *context,const uint8_t *data,uint16_t length)
{
    TestContext_t *test=(TestContext_t *)context;
    assert(length<=sizeof(test->tx));
    (void)memcpy(test->tx,data,length);
    test->tx_length=length;
}

static void TestEncodeAndFragmentedFeed(void)
{
    USB_CommandParser_t parser;
    TestContext_t context={0};
    const uint8_t payload[]={0x10U,0x20U,0x30U};
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t length;

    USB_Command_Init(&parser,Dispatch,Transmit,&context);
    length=USB_Command_Encode(0x42U,USB_COMMAND_INFO,payload,
        sizeof(payload),frame,sizeof(frame));
    assert(length==USB_COMMAND_FRAME_OVERHEAD+sizeof(payload));

    for(uint16_t i=0U;i<length;i++)
        USB_Command_Feed(&parser,&frame[i],1U);

    assert(context.dispatch_count==1U);
    assert(context.last_opcode==USB_COMMAND_INFO);
    assert(context.last_request_length==sizeof(payload));
    assert(memcmp(context.last_request,payload,sizeof(payload))==0);
    assert(context.tx_length==USB_COMMAND_FRAME_OVERHEAD+3U);
    assert(context.tx[0]==USB_COMMAND_SOF0 && context.tx[1]==USB_COMMAND_SOF1);
    assert(context.tx[3]==0x42U);
    assert(context.tx[4]==(USB_COMMAND_INFO|USB_COMMAND_RESPONSE_BIT));
    assert(context.tx[5]==3U && context.tx[7]==USB_COMMAND_STATUS_OK);
    assert(context.tx[8]==0x50U && context.tx[9]==0x4DU);
    assert(parser.frames_received==1U && parser.frames_rejected==0U);
}

static void TestMultipleFramesAndUnknownCommand(void)
{
    USB_CommandParser_t parser;
    TestContext_t context={0};
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t length;

    USB_Command_Init(&parser,Dispatch,Transmit,&context);
    length=USB_Command_Encode(7U,0x55U,NULL,0U,frame,sizeof(frame));
    USB_Command_Feed(&parser,frame,length);
    assert(context.dispatch_count==1U);
    assert(context.tx[4]==(0x55U|USB_COMMAND_RESPONSE_BIT));
    assert(context.tx[7]==USB_COMMAND_STATUS_INVALID_COMMAND);

    length=USB_Command_Encode(8U,USB_COMMAND_INFO,NULL,0U,frame,sizeof(frame));
    USB_Command_Feed(&parser,frame,length);
    assert(context.dispatch_count==2U);
    assert(parser.frames_received==2U);
}

static void TestBadCrcAndOversize(void)
{
    USB_CommandParser_t parser;
    TestContext_t context={0};
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t length;
    const uint8_t payload=0xAAU;

    USB_Command_Init(&parser,Dispatch,Transmit,&context);
    length=USB_Command_Encode(1U,USB_COMMAND_INFO,&payload,1U,
                              frame,sizeof(frame));
    frame[length-1U]^=0x80U;
    USB_Command_Feed(&parser,frame,length);
    assert(context.dispatch_count==0U);
    assert(parser.frames_rejected==1U);

    frame[0]=USB_COMMAND_SOF0;
    frame[1]=USB_COMMAND_SOF1;
    frame[2]=USB_COMMAND_PROTOCOL_VERSION;
    frame[3]=1U;
    frame[4]=USB_COMMAND_INFO;
    frame[5]=0x01U;
    frame[6]=0x01U;
    USB_Command_Feed(&parser,frame,7U);
    assert(parser.frames_rejected==2U);
    assert(parser.sync_state==0U);
}

static void TestNoiseAndResynchronization(void)
{
    USB_CommandParser_t parser;
    TestContext_t context={0};
    uint8_t frame[USB_COMMAND_MAX_FRAME_SIZE];
    uint8_t stream[USB_COMMAND_MAX_FRAME_SIZE+4U];
    uint16_t length;

    USB_Command_Init(&parser,Dispatch,Transmit,&context);
    length=USB_Command_Encode(9U,USB_COMMAND_INFO,NULL,0U,
                              frame,sizeof(frame));
    stream[0]=0x00U; stream[1]=0xFFU;
    stream[2]=USB_COMMAND_SOF0; stream[3]=0x00U;
    (void)memcpy(&stream[4],frame,length);
    USB_Command_Feed(&parser,stream,(uint16_t)(length+4U));
    assert(context.dispatch_count==1U);
    assert(parser.frames_received==1U);
}

int main(void)
{
    TestEncodeAndFragmentedFeed();
    TestMultipleFramesAndUnknownCommand();
    TestBadCrcAndOversize();
    TestNoiseAndResynchronization();
    puts("USB command protocol tests passed.");
    return 0;
}
