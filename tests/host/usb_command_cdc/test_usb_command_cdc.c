#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../../Drivers/usb/app/usb_command_cdc.h"

static CDC_ACM_RxCallback_t g_rx;
static CDC_ACM_TxCallback_t g_tx;
static void *g_io_context;
static uint8_t g_last_tx[USB_COMMAND_MAX_FRAME_SIZE];
static uint16_t g_last_tx_length;
static uint8_t g_tx_busy;

void CDC_ACM_SetIoCallbacks(CDC_ACM_t *cdc, CDC_ACM_RxCallback_t rx,
                            CDC_ACM_TxCallback_t tx, void *context)
{
    (void)cdc; g_rx=rx; g_tx=tx; g_io_context=context;
}
USB_Status_t CDC_ACM_Transmit(CDC_ACM_t *cdc, const uint8_t *data,
                              uint16_t length)
{
    (void)cdc;
    if (g_tx_busy) return USB_STATUS_BUSY;
    memcpy(g_last_tx,data,length); g_last_tx_length=length;
    g_tx_busy=1U; return USB_STATUS_OK;
}
static USB_CommandStatus_t Dispatch(void *ctx,uint8_t opcode,
    const uint8_t *request,uint16_t request_length,uint8_t *response,
    uint16_t capacity,uint16_t *response_length)
{
    (void)ctx;(void)request;
    assert(request_length==0U && capacity>=1U);
    if(opcode!=USB_COMMAND_INFO) return USB_COMMAND_STATUS_INVALID_COMMAND;
    response[0]=0x42U; *response_length=1U;
    return USB_COMMAND_STATUS_OK;
}
static void CompleteTx(void)
{
    assert(g_tx_busy!=0U); g_tx_busy=0U;
    g_tx(g_io_context,USB_STATUS_OK);
}
static void TestCdcCommandBridge(void)
{
    USB_CommandCdc_t bridge; CDC_ACM_t cdc={0};
    uint8_t request[USB_COMMAND_FRAME_OVERHEAD];
    uint16_t length;
    USB_CommandCdc_Init(&bridge,&cdc,Dispatch,NULL);
    length=USB_Command_Encode(7U,USB_COMMAND_INFO,NULL,0U,
                              request,sizeof(request));
    assert(length==sizeof(request));
    g_rx(g_io_context,request,length);
    assert(bridge.tx_count==0U && bridge.tx_in_flight==0U);
    USB_CommandCdc_Poll(&bridge);
    assert(bridge.tx_count==1U && bridge.tx_in_flight==1U);
    /* 9-byte frame overhead + status byte + one response data byte. */
    assert(g_last_tx_length==11U);
    assert(g_last_tx[3]==7U);
    assert(g_last_tx[4]==(USB_COMMAND_INFO|USB_COMMAND_RESPONSE_BIT));
    assert(g_last_tx[5]==2U && g_last_tx[6]==0U);
    assert(g_last_tx[7]==USB_COMMAND_STATUS_OK && g_last_tx[8]==0x42U);
    CompleteTx();
    USB_CommandCdc_Poll(&bridge);
    assert(bridge.tx_count==0U && bridge.tx_in_flight==0U);
}
static void TestBusyRetry(void)
{
    USB_CommandCdc_t bridge; CDC_ACM_t cdc={0};
    uint8_t request[USB_COMMAND_FRAME_OVERHEAD];
    uint16_t length;
    USB_CommandCdc_Init(&bridge,&cdc,Dispatch,NULL);
    g_tx_busy=1U;
    length=USB_Command_Encode(8U,USB_COMMAND_INFO,NULL,0U,
                              request,sizeof(request));
    g_rx(g_io_context,request,length);
    USB_CommandCdc_Poll(&bridge);
    assert(bridge.tx_count==1U && bridge.tx_in_flight==0U);
    g_tx_busy=0U;
    USB_CommandCdc_Poll(&bridge);
    assert(bridge.tx_in_flight==1U && bridge.tx_count==1U);
    CompleteTx();
    USB_CommandCdc_Poll(&bridge);
    assert(bridge.tx_count==0U);
}
int main(void)
{
    TestCdcCommandBridge(); TestBusyRetry();
    puts("USB CDC command bridge tests passed."); return 0;
}
