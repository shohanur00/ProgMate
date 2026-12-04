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
int main(void)
{
    TestInitAndDefaults(); TestSetControlLineState();
    TestSetLineCoding(); TestGetLineCoding(); TestInvalidLineCodingAndRequests();
    puts("USB CDC class tests passed."); return 0;
}
