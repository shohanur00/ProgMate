#ifndef USB_COMMAND_CDC_H
#define USB_COMMAND_CDC_H

#include <stdint.h>
#include "../class/cdc/cdc_acm.h"
#include "usb_command.h"

#ifdef __cplusplus
extern "C" {
#endif

#define USB_COMMAND_CDC_TX_QUEUE_DEPTH 8U
#define USB_COMMAND_CDC_RX_QUEUE_DEPTH 4U
#define USB_COMMAND_CDC_RX_PACKET_SIZE 64U

typedef struct
{
    uint8_t data[USB_COMMAND_MAX_FRAME_SIZE];
    uint16_t length;
} USB_CommandCdcTxSlot_t;

typedef struct
{
    uint8_t data[USB_COMMAND_CDC_RX_PACKET_SIZE];
    uint16_t length;
} USB_CommandCdcRxSlot_t;

typedef struct
{
    CDC_ACM_t *cdc;
    USB_CommandParser_t parser;
    USB_CommandDispatch_t application_dispatch;
    void *application_context;
    USB_CommandCdcTxSlot_t tx_queue[USB_COMMAND_CDC_TX_QUEUE_DEPTH];
    USB_CommandCdcRxSlot_t rx_queue[USB_COMMAND_CDC_RX_QUEUE_DEPTH];
    uint8_t tx_head;
    uint8_t tx_count;
    uint8_t tx_in_flight;
    volatile uint8_t tx_complete;
    volatile uint8_t tx_complete_status;
    volatile uint8_t rx_head;
    volatile uint8_t rx_tail;
    uint32_t tx_queue_overflows;
    volatile uint32_t rx_queue_overflows;
    uint32_t tx_errors;
} USB_CommandCdc_t;

void USB_CommandCdc_Init(USB_CommandCdc_t *bridge, CDC_ACM_t *cdc,
                         USB_CommandDispatch_t dispatch,
                         void *application_context);
void USB_CommandCdc_Poll(USB_CommandCdc_t *bridge);

#ifdef __cplusplus
}
#endif
#endif
