#ifndef CDC_ACM_H
#define CDC_ACM_H
#include <stdint.h>
#include "../usb_class.h"
#include "cdc_descriptors.h"
#include "../../core/usb_device.h"
#ifdef __cplusplus
extern "C" {
#endif
#define CDC_ACM_REQUEST_SET_LINE_CODING 0x20U
#define CDC_ACM_REQUEST_SET_CONTROL_LINE_STATE 0x22U
#define CDC_ACM_CONTROL_INTERFACE 0U
#define CDC_ACM_LINE_CODING_LENGTH 7U
typedef struct {
    uint32_t baud_rate;
    uint8_t stop_bits;
    uint8_t parity;
    uint8_t data_bits;
} CDC_ACM_LineCoding_t;
typedef void (*CDC_ACM_RxCallback_t)(void *context, const uint8_t *data, uint16_t length);
typedef void (*CDC_ACM_TxCallback_t)(void *context, USB_Status_t status);
typedef struct {
    CDC_ACM_LineCoding_t line_coding;
    uint8_t dtr;
    uint8_t rts;
    uint8_t initialized;
    uint8_t line_coding_buffer[CDC_ACM_LINE_CODING_LENGTH];
    uint8_t control_in_buffer[CDC_ACM_LINE_CODING_LENGTH];
    USB_Device_t *device;
    CDC_ACM_RxCallback_t rx_callback;
    CDC_ACM_TxCallback_t tx_callback;
    void *io_context;
    uint8_t rx_buffer[CDC_ACM_FS_BULK_MAX_PACKET_SIZE];
    uint8_t rx_open, tx_open, notification_open, rx_armed, tx_busy, configured;
} CDC_ACM_t;
/* Initialize context to 115200-8-N-1 before USB_Device_Init(). */
void CDC_ACM_ContextInit(CDC_ACM_t *cdc);
const USB_ClassDriver_t *CDC_ACM_GetClassDriver(void);
void CDC_ACM_BindDevice(CDC_ACM_t *cdc, USB_Device_t *device);
void CDC_ACM_SetIoCallbacks(CDC_ACM_t *cdc, CDC_ACM_RxCallback_t rx_callback, CDC_ACM_TxCallback_t tx_callback, void *context);
USB_Status_t CDC_ACM_SetConfiguration(void *context, uint8_t configuration);
USB_Status_t CDC_ACM_Transmit(CDC_ACM_t *cdc, const uint8_t *data, uint16_t length);
USB_Status_t CDC_ACM_SetupRequest(void *context,
                                  const USB_SetupPacket_t *setup);
USB_Status_t CDC_ACM_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer,
    uint16_t *length);
USB_Status_t CDC_ACM_ControlOutPrepare(void *context,
    const USB_SetupPacket_t *setup, uint8_t **buffer, uint16_t *capacity);
USB_Status_t CDC_ACM_ControlOutComplete(void *context,
    const USB_SetupPacket_t *setup, const uint8_t *data, uint16_t length);
#ifdef __cplusplus
}
#endif
#endif
