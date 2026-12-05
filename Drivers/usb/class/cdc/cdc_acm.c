#include "cdc_acm.h"
#include <stddef.h>
#include <string.h>
static USB_Status_t CDC_ACM_Init(void *context)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if (cdc==NULL) return USB_STATUS_INVALID_PARAM;
    cdc->rx_open=0U;
    cdc->tx_open=0U;
    cdc->notification_open=0U;
    cdc->rx_armed=0U;
    cdc->tx_busy=0U;
    cdc->configured=0U;
    cdc->dtr=0U;
    cdc->rts=0U;
    cdc->initialized=1U;
    return USB_STATUS_OK;
}
static void CDC_ACM_Deinit(void *context)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if (cdc==NULL) return;
    if (cdc->tx_busy!=0U && cdc->tx_callback!=NULL)
        cdc->tx_callback(cdc->io_context,USB_STATUS_ERROR);
    cdc->initialized=0U;
    cdc->dtr=0U;
    cdc->rts=0U;
    cdc->configured=0U;
    cdc->rx_open=0U;
    cdc->tx_open=0U;
    cdc->notification_open=0U;
    cdc->rx_armed=0U;
    cdc->tx_busy=0U;
}
void CDC_ACM_BindDevice(CDC_ACM_t *cdc, USB_Device_t *device)
{
    if (cdc==NULL) return;
    cdc->device=device;
}

void CDC_ACM_SetIoCallbacks(CDC_ACM_t *cdc,
    CDC_ACM_RxCallback_t rx_callback, CDC_ACM_TxCallback_t tx_callback,
    void *context)
{
    if (cdc==NULL) return;
    cdc->rx_callback=rx_callback;
    cdc->tx_callback=tx_callback;
    cdc->io_context=context;
}

static USB_Status_t CDC_ACM_ArmRx(CDC_ACM_t *cdc)
{
    USB_Status_t status;
    if ((cdc==NULL) || (cdc->device==NULL) || (cdc->configured==0U) ||
        (cdc->rx_open==0U)) return USB_STATUS_NOT_INITIALIZED;
    if (cdc->rx_armed!=0U) return USB_STATUS_BUSY;
    status=USB_Endpoint_Transfer(cdc->device,CDC_ACM_EP_DATA_OUT,
        cdc->rx_buffer,(uint16_t)sizeof(cdc->rx_buffer));
    if (status==USB_STATUS_OK) cdc->rx_armed=1U;
    return status;
}

USB_Status_t CDC_ACM_SetConfiguration(void *context, uint8_t configuration)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    USB_Status_t status;
    if ((cdc==NULL) || (cdc->device==NULL))
        return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;

    if (configuration==0U) {
        if (cdc->tx_open!=0U) {
            status=USB_Endpoint_Close(cdc->device,CDC_ACM_EP_DATA_IN);
            if (status!=USB_STATUS_OK) return status;
            cdc->tx_open=0U;
            if (cdc->tx_busy!=0U && cdc->tx_callback!=NULL)
                cdc->tx_callback(cdc->io_context,USB_STATUS_ERROR);
            cdc->tx_busy=0U;
        }
        if (cdc->rx_open!=0U) {
            status=USB_Endpoint_Close(cdc->device,CDC_ACM_EP_DATA_OUT);
            if (status!=USB_STATUS_OK) return status;
            cdc->rx_open=0U;
        }
        if (cdc->notification_open!=0U) {
            status=USB_Endpoint_Close(cdc->device,CDC_ACM_EP_NOTIFICATION);
            if (status!=USB_STATUS_OK) return status;
            cdc->notification_open=0U;
        }
        cdc->rx_armed=0U;
        cdc->configured=0U;
        return USB_STATUS_OK;
    }
    if (configuration!=CDC_ACM_CONFIGURATION_VALUE)
        return USB_STATUS_UNSUPPORTED;
    if (cdc->configured!=0U) return USB_STATUS_OK;

    /* The CDC ACM control interface declares an interrupt-IN notification EP. */
    if (cdc->notification_open==0U) {
        status=USB_Endpoint_Open(cdc->device,CDC_ACM_EP_NOTIFICATION,
            USB_ENDPOINT_INTERRUPT,CDC_ACM_FS_NOTIFICATION_PACKET_SIZE,16U);
        if (status!=USB_STATUS_OK) return status;
        cdc->notification_open=1U;
    }

    if (cdc->rx_open==0U) {
        status=USB_Endpoint_Open(cdc->device,CDC_ACM_EP_DATA_OUT,
            USB_ENDPOINT_BULK,CDC_ACM_FS_BULK_MAX_PACKET_SIZE,0U);
        if (status!=USB_STATUS_OK) goto rollback;
        cdc->rx_open=1U;
    }

    if (cdc->tx_open==0U) {
        status=USB_Endpoint_Open(cdc->device,CDC_ACM_EP_DATA_IN,
            USB_ENDPOINT_BULK,CDC_ACM_FS_BULK_MAX_PACKET_SIZE,0U);
        if (status!=USB_STATUS_OK) goto rollback;
        cdc->tx_open=1U;
    }

    cdc->configured=1U;
    status=CDC_ACM_ArmRx(cdc);
    if (status==USB_STATUS_OK) return USB_STATUS_OK;
    cdc->configured=0U;

rollback:
    if (cdc->tx_open!=0U &&
        USB_Endpoint_Close(cdc->device,CDC_ACM_EP_DATA_IN)==USB_STATUS_OK)
        cdc->tx_open=0U;
    if (cdc->rx_open!=0U &&
        USB_Endpoint_Close(cdc->device,CDC_ACM_EP_DATA_OUT)==USB_STATUS_OK) {
        cdc->rx_open=0U;
        cdc->rx_armed=0U;
    }
    if (cdc->notification_open!=0U &&
        USB_Endpoint_Close(cdc->device,CDC_ACM_EP_NOTIFICATION)==USB_STATUS_OK)
        cdc->notification_open=0U;
    return status;
}

USB_Status_t CDC_ACM_Transmit(CDC_ACM_t *cdc,
    const uint8_t *data, uint16_t length)
{
    USB_Status_t status;
    if ((cdc==NULL) || (data==NULL) || (length==0U))
        return USB_STATUS_INVALID_PARAM;
    if ((cdc->configured==0U) || (cdc->tx_open==0U) || (cdc->device==NULL))
        return USB_STATUS_NOT_INITIALIZED;
    if (cdc->tx_busy!=0U) return USB_STATUS_BUSY;
    /* Set before submit: the completion IRQ may run before submit returns. */
    cdc->tx_busy=1U;
    status=USB_Endpoint_Transfer(cdc->device,CDC_ACM_EP_DATA_IN,
        (uint8_t *)data,length);
    if (status!=USB_STATUS_OK) cdc->tx_busy=0U;
    return status;
}

static USB_Status_t CDC_ACM_OnEvent(void *context, const USB_Event_t *event)
{
    CDC_ACM_t *cdc=(CDC_ACM_t *)context;
    if ((cdc==NULL) || (event==NULL)) return USB_STATUS_INVALID_PARAM;
    if (cdc->initialized==0U) return USB_STATUS_NOT_INITIALIZED;
    if (event->type==USB_EVENT_BUS_RESET) {
        cdc->dtr=0U;
        cdc->rts=0U;
        cdc->configured=0U;
        cdc->rx_open=0U;
        cdc->tx_open=0U;
        cdc->notification_open=0U;
        cdc->rx_armed=0U;
        if (cdc->tx_busy!=0U && cdc->tx_callback!=NULL)
            cdc->tx_callback(cdc->io_context,USB_STATUS_ERROR);
        cdc->tx_busy=0U;
        return USB_STATUS_OK;
    }
    if ((event->type==USB_EVENT_DATA_OUT) &&
        (event->endpoint_address==CDC_ACM_EP_DATA_OUT)) {
        cdc->rx_armed=0U;
        if ((cdc->configured==0U) || (event->data_length>sizeof(cdc->rx_buffer)))
            return USB_STATUS_ERROR;
        if ((event->data_length!=0U) && (cdc->rx_callback!=NULL))
            cdc->rx_callback(cdc->io_context,cdc->rx_buffer,event->data_length);
        return CDC_ACM_ArmRx(cdc);
    }
    if ((event->type==USB_EVENT_DATA_IN) &&
        (event->endpoint_address==CDC_ACM_EP_DATA_IN)) {
        if (cdc->tx_busy!=0U) {
            cdc->tx_busy=0U;
            if (cdc->tx_callback!=NULL)
                cdc->tx_callback(cdc->io_context,USB_STATUS_OK);
        }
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
