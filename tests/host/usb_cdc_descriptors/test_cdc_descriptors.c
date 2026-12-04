#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../../../Drivers/usb/class/cdc/cdc_descriptors.h"
static void TestDevice(void)
{
    CDC_DescriptorIdentity_t id={0x1209U,0x0001U,0x0100U,"PM","Programmer","123"};
    const uint8_t *d=NULL; uint16_t n=0U;
    assert(CDC_Descriptors_Get(&id,1U,0U,0U,&d,&n)==USB_STATUS_OK);
    assert(n==18U && d[0]==18U && d[1]==1U);
    assert(d[8]==0x09U && d[9]==0x12U && d[10]==1U && d[11]==0U);
    assert(d[14]==1U && d[15]==2U && d[16]==3U);
}
static void TestConfiguration(void)
{
    CDC_DescriptorIdentity_t id={0}; const uint8_t *d=NULL; uint16_t n=0U;
    assert(CDC_Descriptors_Get(&id,2U,0U,0U,&d,&n)==USB_STATUS_OK);
    assert(n==75U && d[0]==9U && d[1]==2U);
    assert(((uint16_t)d[2] | ((uint16_t)d[3]<<8U))==n);
    assert(d[4]==2U);
    assert(d[47]==0x81U && d[48]==3U);
    assert(d[63]==0x02U && d[64]==2U);
    assert(d[70]==0x82U && d[71]==2U);
}
static void TestStringsAndErrors(void)
{
    CDC_DescriptorIdentity_t id={0x1209U,1U,0x100U,"PM",NULL,NULL};
    const uint8_t *d=NULL; uint16_t n=0U;
    assert(CDC_Descriptors_Get(&id,3U,0U,0U,&d,&n)==USB_STATUS_OK);
    assert(n==4U && d[2]==9U && d[3]==4U);
    assert(CDC_Descriptors_Get(&id,3U,1U,0x0409U,&d,&n)==USB_STATUS_OK);
    assert(n==6U && d[2]=='P' && d[3]==0U && d[4]=='M' && d[5]==0U);
    assert(CDC_Descriptors_Get(NULL,1U,0U,0U,&d,&n)==USB_STATUS_INVALID_PARAM);
    assert(CDC_Descriptors_Get(&id,1U,1U,0U,&d,&n)==USB_STATUS_UNSUPPORTED);
    assert(CDC_Descriptors_Get(&id,3U,1U,0x0411U,&d,&n)==USB_STATUS_UNSUPPORTED);
}
int main(void)
{
    TestDevice(); TestConfiguration(); TestStringsAndErrors();
    puts("USB CDC descriptor tests passed."); return 0;
}
