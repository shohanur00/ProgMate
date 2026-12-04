#include "cdc_acm.h"
#include <stddef.h>
#include <string.h>
static USB_Status_t CDC_ACM_Init(void *context)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if (cdc==NULL) return USB_STATUS_INVALID_PARAM;
    cdc->initialized=1U;
    return USB_STATUS_OK;
}
static void CDC_ACM_Deinit(void *context)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if (cdc==NULL) return;
    cdc->initialized=0U;
    cdc->dtr=0U;
    cdc->rts=0U;
}
static USB_Status_t CDC_ACM_OnEvent(void *context, const USB_Event_t *event)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if ((cdc==NULL) || (event==NULL)) return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if (event->type==USB_EVENT_BUS_RESET) {
        cdc->dtr=0U;
        cdc->rts=0U;
    }
    return USB_STATUS_OK;
}
static const USB_ClassDriver_t g_cdc_driver = {
    CDC_ACM_Init, CDC_ACM_Deinit, CDC_ACM_OnEvent
};
void CDC_ACM_ContextInit(CDC_ACM_t *cdc)
{
    if (cdc==NULL) return;
    (void)memset(cdc,0,sizeof(*cdc));
    cdc->line_coding.baud_rate=115200U;
    cdc->line_coding.stop_bits=0U;
    cdc->line_coding.parity=0U;
    cdc->line_coding.data_bits=8U;
}
const USB_ClassDriver_t *CDC_ACM_GetClassDriver(void)
{
    return &g_cdc_driver;
}
USB_Status_t CDC_ACM_SetupRequest(void *context,
                                  const USB_SetupPacket_t *setup)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if ((cdc==NULL) || (setup==NULL)) return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if (setup->bmRequestType!=0x21U ||
        setup->wIndex!=CDC_ACM_CONTROL_INTERFACE) return USB_STATUS_UNSUPPORTED;
    if (setup->bRequest==CDC_ACM_REQUEST_SET_CONTROL_LINE_STATE) {
        if (setup->wLength!=0U || setup->wValue>3U)
            return USB_STATUS_UNSUPPORTED;
        cdc->dtr=(uint8_t)(setup->wValue & 1U);
        cdc->rts=(uint8_t)((setup->wValue >> 1U) & 1U);
        return USB_STATUS_OK;
    }
    if (setup->bRequest==CDC_ACM_REQUEST_SET_LINE_CODING) {
        if (setup->wLength!=CDC_ACM_LINE_CODING_LENGTH)
            return USB_STATUS_UNSUPPORTED;
        return USB_STATUS_OK;
    }
    return USB_STATUS_UNSUPPORTED;
}
USB_Status_t CDC_ACM_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer,
    uint16_t *length)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    uint32_t baud;
    if ((cdc==NULL) || (setup==NULL) || (buffer==NULL) || (length==NULL))
        return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if ((setup->bmRequestType!=0xA1U) || (setup->bRequest!=0x21U) ||
        (setup->wIndex!=CDC_ACM_CONTROL_INTERFACE) || (setup->wValue!=0U) ||
        (setup->wLength==0U))
        return USB_STATUS_UNSUPPORTED;

    baud=cdc->line_coding.baud_rate;
    cdc->control_in_buffer[0]=(uint8_t)baud;
    cdc->control_in_buffer[1]=(uint8_t)(baud>>8U);
    cdc->control_in_buffer[2]=(uint8_t)(baud>>16U);
    cdc->control_in_buffer[3]=(uint8_t)(baud>>24U);
    cdc->control_in_buffer[4]=cdc->line_coding.stop_bits;
    cdc->control_in_buffer[5]=cdc->line_coding.parity;
    cdc->control_in_buffer[6]=cdc->line_coding.data_bits;
    *buffer=cdc->control_in_buffer;
    *length=CDC_ACM_LINE_CODING_LENGTH;
    return USB_STATUS_OK;
}

USB_Status_t CDC_ACM_ControlOutPrepare(void *context,
    const USB_SetupPacket_t *setup, uint8_t **buffer, uint16_t *capacity)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if ((cdc==NULL) || (setup==NULL) || (buffer==NULL) || (capacity==NULL))
        return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if ((setup->bmRequestType!=0x21U) ||
        (setup->bRequest!=CDC_ACM_REQUEST_SET_LINE_CODING) ||
        (setup->wIndex!=CDC_ACM_CONTROL_INTERFACE) ||
        (setup->wLength!=CDC_ACM_LINE_CODING_LENGTH))
        return USB_STATUS_UNSUPPORTED;
    *buffer=cdc->line_coding_buffer;
    *capacity=sizeof(cdc->line_coding_buffer);
    return USB_STATUS_OK;
}
USB_Status_t CDC_ACM_ControlOutComplete(void *context,
    const USB_SetupPacket_t *setup, const uint8_t *data, uint16_t length)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    uint32_t baud;
    if ((cdc==NULL) || (setup==NULL) || (data==NULL))
        return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if ((setup->bmRequestType!=0x21U) ||
        (setup->bRequest!=CDC_ACM_REQUEST_SET_LINE_CODING) ||
        (setup->wIndex!=CDC_ACM_CONTROL_INTERFACE) ||
        (length!=CDC_ACM_LINE_CODING_LENGTH))
        return USB_STATUS_UNSUPPORTED;
    baud=(uint32_t)data[0] | ((uint32_t)data[1]<<8U) |
         ((uint32_t)data[2]<<16U) | ((uint32_t)data[3]<<24U);
    if ((baud==0U) || (data[4]>2U) || (data[5]>4U) ||
        (data[6]<5U) || (data[6]>8U))
        return USB_STATUS_INVALID_PARAM;
    cdc->line_coding.baud_rate=baud;
    cdc->line_coding.stop_bits=data[4];
    cdc->line_coding.parity=data[5];
    cdc->line_coding.data_bits=data[6];
    return USB_STATUS_OK;
}
