#ifndef CDC_DESCRIPTORS_H
#define CDC_DESCRIPTORS_H
#include <stdint.h>
#include "../../core/usb_types.h"
#ifdef __cplusplus
extern "C" {
#endif
#define CDC_DESCRIPTOR_TYPE_DEVICE 0x01U
#define CDC_DESCRIPTOR_TYPE_CONFIGURATION 0x02U
#define CDC_DESCRIPTOR_TYPE_STRING 0x03U
#define CDC_ACM_CONFIGURATION_VALUE 0x01U
#define CDC_ACM_EP_NOTIFICATION 0x81U
#define CDC_ACM_EP_DATA_OUT 0x02U
#define CDC_ACM_EP_DATA_IN 0x82U
#define CDC_ACM_FS_BULK_MAX_PACKET_SIZE 64U
#define CDC_ACM_FS_NOTIFICATION_PACKET_SIZE 8U
typedef struct {
    uint16_t vendor_id;
    uint16_t product_id;
    uint16_t device_release;
    const char *manufacturer;
    const char *product;
    const char *serial_number;
} CDC_DescriptorIdentity_t;
/* Identity and strings must remain valid for the device lifetime.
 * VID/PID are product-owner supplied; this library assigns no production IDs. */
USB_Status_t CDC_Descriptors_Get(void *context, uint8_t descriptor_type,
    uint8_t descriptor_index, uint16_t language_id,
    const uint8_t **descriptor, uint16_t *descriptor_length);
#ifdef __cplusplus
}
#endif
#endif
