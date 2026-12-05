#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../../../Drivers/usb/class/cdc/cdc_acm.h"
static void TestInitAndDefaults(void)
{
    CDC_ACM_t c; const USB_ClassDriver_t *driver;
    CDC_ACM_ContextInit(&c);
    assert(c.line_coding.baud_rate==115200U && c.line_coding.data_bits==8U);
    driver=CDC_ACM_GetClassDriver();
    assert(driver!=NULL && driver->init(&c)==USB_STATUS_OK);
    assert(c.initialized==1U);
    driver->deinit(&c); assert(c.initialized==0U);
}
static void TestSetControlLineState(void)
{
    CDC_ACM_t c; USB_SetupPacket_t s={0x21U,0x22U,3U,0U,0U};
    CDC_ACM_ContextInit(&c); assert(CDC_ACM_GetClassDriver()->init(&c)==USB_STATUS_OK);
    assert(CDC_ACM_SetupRequest(&c,&s)==USB_STATUS_OK);
    assert(c.dtr==1U && c.rts==1U);
    s.wValue=1U;
    assert(CDC_ACM_SetupRequest(&c,&s)==USB_STATUS_OK);
    assert(c.dtr==1U && c.rts==0U);
    s.wValue=4U;
    assert(CDC_ACM_SetupRequest(&c,&s)==USB_STATUS_UNSUPPORTED);
}
static void TestSetLineCoding(void)
{
    CDC_ACM_t c; USB_SetupPacket_t s={0x21U,0x20U,0U,0U,7U};
    uint8_t *buffer=NULL; uint16_t capacity=0U;
    const uint8_t coding[7]={0x00U,0xC2U,0x01U,0x00U,0U,0U,8U};
    CDC_ACM_ContextInit(&c); assert(CDC_ACM_GetClassDriver()->init(&c)==USB_STATUS_OK);
    assert(CDC_ACM_ControlOutPrepare(&c,&s,&buffer,&capacity)==USB_STATUS_OK);
    assert(buffer!=NULL && capacity==7U);
    for (uint16_t i=0U;i<7U;i++) buffer[i]=coding[i];
    assert(CDC_ACM_ControlOutComplete(&c,&s,buffer,7U)==USB_STATUS_OK);
    assert(c.line_coding.baud_rate==115200U && c.line_coding.data_bits==8U);
}
static void TestGetLineCoding(void)
{
    CDC_ACM_t c; USB_SetupPacket_t setup={0xA1U,0x21U,0U,0U,7U};
    const uint8_t *buffer=NULL; uint16_t length=0U;
    const uint8_t coding[7]={0x00U,0xC2U,0x01U,0x00U,0U,0U,8U};
    uint8_t *out=NULL; uint16_t capacity=0U;
    USB_SetupPacket_t set={0x21U,0x20U,0U,0U,7U};

    CDC_ACM_ContextInit(&c);
    assert(CDC_ACM_GetClassDriver()->init(&c)==USB_STATUS_OK);
    assert(CDC_ACM_ControlInPrepare(&c,&setup,&buffer,&length)==USB_STATUS_OK);
    assert(length==7U && buffer!=NULL);
    assert(buffer[0]==0x00U && buffer[1]==0xC2U &&
           buffer[2]==0x01U && buffer[3]==0x00U);
    assert(buffer[4]==0U && buffer[5]==0U && buffer[6]==8U);

    assert(CDC_ACM_ControlOutPrepare(&c,&set,&out,&capacity)==USB_STATUS_OK);
    for(uint16_t i=0U;i<7U;i++) out[i]=coding[i];
    assert(CDC_ACM_ControlOutComplete(&c,&set,out,7U)==USB_STATUS_OK);
    assert(CDC_ACM_ControlInPrepare(&c,&setup,&buffer,&length)==USB_STATUS_OK);
    for(uint16_t i=0U;i<7U;i++) assert(buffer[i]==coding[i]);

    setup.bRequest=0x20U;
    assert(CDC_ACM_ControlInPrepare(&c,&setup,&buffer,&length)==USB_STATUS_UNSUPPORTED);
}
static void TestInvalidLineCodingAndRequests(void)
{
    CDC_ACM_t c; USB_SetupPacket_t s={0x21U,0x20U,0U,0U,7U};
    const uint8_t invalid[7]={0U,0U,0U,0U,3U,0U,8U};
    CDC_ACM_ContextInit(&c); assert(CDC_ACM_GetClassDriver()->init(&c)==USB_STATUS_OK);
    assert(CDC_ACM_ControlOutComplete(&c,&s,invalid,7U)==USB_STATUS_INVALID_PARAM);
    s.wLength=6U;
    assert(CDC_ACM_SetupRequest(&c,&s)==USB_STATUS_UNSUPPORTED);
    s.wLength=7U; s.bmRequestType=0xA1U;
    assert(CDC_ACM_ControlOutPrepare(&c,&s,(uint8_t **)&invalid,(uint16_t *)&s.wLength)==USB_STATUS_UNSUPPORTED);
}

static uint8_t g_rx_count, g_tx_count;
static uint16_t g_rx_length;
static USB_Status_t H_Ok(void *ctx) { (void)ctx; return USB_STATUS_OK; }
static void H_Void(void *ctx) { (void)ctx; }
static USB_Status_t H_Address(void *ctx,uint8_t a) { (void)ctx;(void)a;return USB_STATUS_OK; }
static USB_Status_t H_Open(void *ctx,uint8_t a,USB_EndpointType_t t,uint16_t m,uint8_t i)
{ (void)ctx;(void)a;(void)t;(void)m;(void)i;return USB_STATUS_OK; }
static USB_Status_t H_Close(void *ctx,uint8_t a) { (void)ctx;(void)a;return USB_STATUS_OK; }
static USB_Device_t *g_complete_in_submit;
static USB_Status_t H_Transfer(void *ctx,uint8_t a,uint8_t *b,uint16_t n)
{
    (void)ctx;(void)b;(void)n;
    if (g_complete_in_submit!=NULL && a==CDC_ACM_EP_DATA_IN) {
        USB_Event_t e={0};
        e.type=USB_EVENT_DATA_IN; e.endpoint_address=a;
        assert(USB_Device_OnEvent(g_complete_in_submit,&e)==USB_STATUS_OK);
    }
    return USB_STATUS_OK;
}
static USB_Status_t H_Endpoint(void *ctx,uint8_t a) { (void)ctx;(void)a;return USB_STATUS_OK; }
static void H_Irq(void *ctx) { (void)ctx; }
static const USB_HAL_Driver_t g_hal={
    H_Ok,H_Void,H_Ok,H_Void,H_Address,H_Open,H_Close,H_Transfer,
    H_Endpoint,H_Endpoint,H_Irq,H_Endpoint
};
static void OnRx(void *ctx,const uint8_t *data,uint16_t length)
{ (void)ctx;assert(data[0]=='P');g_rx_count++;g_rx_length=length; }
static void OnTx(void *ctx,USB_Status_t status)
{ (void)ctx;assert(status==USB_STATUS_OK);g_tx_count++; }

static void TestBulkTransport(void)
{
    CDC_ACM_t c;
    USB_Device_t device;
    USB_DeviceConfig_t cfg={0};
    USB_Event_t event={0};
    const uint8_t tx[]={1U,2U,3U};

    CDC_ACM_ContextInit(&c);
    cfg.hal=&g_hal;
    cfg.class_driver=CDC_ACM_GetClassDriver();
    cfg.class_context=&c;
    cfg.set_configuration=CDC_ACM_SetConfiguration;
    cfg.configuration_context=&c;
    CDC_ACM_BindDevice(&c,&device);
    CDC_ACM_SetIoCallbacks(&c,OnRx,OnTx,NULL);
    assert(USB_Device_Init(&device,&cfg)==USB_STATUS_OK);

    event.type=USB_EVENT_BUS_RESET;
    event.speed=USB_SPEED_FULL;
    assert(USB_Device_OnEvent(&device,&event)==USB_STATUS_OK);
    assert(CDC_ACM_SetConfiguration(&c,2U)==USB_STATUS_UNSUPPORTED);
    assert(CDC_ACM_SetConfiguration(&c,CDC_ACM_CONFIGURATION_VALUE)==USB_STATUS_OK);
    assert(c.configured==1U && c.rx_armed==1U);
    assert(c.notification_open==1U);
    assert(device.endpoints[2].address==CDC_ACM_EP_NOTIFICATION);
    assert(device.endpoints[3].address==CDC_ACM_EP_DATA_OUT);
    assert(device.endpoints[4].address==CDC_ACM_EP_DATA_IN);

    c.rx_buffer[0]='P'; c.rx_buffer[1]='M'; c.rx_buffer[2]='!';
    event.type=USB_EVENT_DATA_OUT;
    event.endpoint_address=CDC_ACM_EP_DATA_OUT;
    event.data_length=3U;
    assert(USB_Device_OnEvent(&device,&event)==USB_STATUS_OK);
    assert(g_rx_count==1U && g_rx_length==3U && c.rx_armed==1U);

    assert(CDC_ACM_Transmit(&c,tx,sizeof(tx))==USB_STATUS_OK);
    assert(CDC_ACM_Transmit(&c,tx,sizeof(tx))==USB_STATUS_BUSY);
    assert(c.tx_busy==1U);
    event.type=USB_EVENT_DATA_IN;
    event.endpoint_address=CDC_ACM_EP_DATA_IN;
    assert(USB_Device_OnEvent(&device,&event)==USB_STATUS_OK);
    assert(g_tx_count==1U && c.tx_busy==0U);

    /* Completion may interrupt the submit call before it returns. */
    g_complete_in_submit=&device;
    assert(CDC_ACM_Transmit(&c,tx,sizeof(tx))==USB_STATUS_OK);
    assert(g_tx_count==2U && c.tx_busy==0U);
    g_complete_in_submit=NULL;

    assert(CDC_ACM_SetConfiguration(&c,0U)==USB_STATUS_OK);
    assert(c.configured==0U && c.rx_open==0U && c.tx_open==0U && c.notification_open==0U);
    assert(USB_Device_Stop(&device)==USB_STATUS_OK);
}

int main(void)
{
    TestInitAndDefaults(); TestSetControlLineState();
    TestSetLineCoding(); TestGetLineCoding(); TestInvalidLineCodingAndRequests();
    TestBulkTransport();
    puts("USB CDC class tests passed."); return 0;
}
