/* USB core entry points and interrupt dispatch. */
#include "usb_core.h"
USB_Status_t USB_Core_Init(USB_Device_t *d,const USB_DeviceConfig_t *c) { return USB_Device_Init(d,c); }
USB_Status_t USB_Core_Start(USB_Device_t *d) { return USB_Device_Start(d); }
void USB_Core_Stop(USB_Device_t *d) { USB_Device_Stop(d); }
USB_Status_t USB_Core_OnEvent(USB_Device_t *d,const USB_Event_t *e) { return USB_Device_OnEvent(d,e); }
void USB_Core_IRQHandler(USB_Device_t *d) { if((d!=NULL)&&(d->initialized!=0U)) d->config.hal->irq_handler(d->config.hal_context); }
