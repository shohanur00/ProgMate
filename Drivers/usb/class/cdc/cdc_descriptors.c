#include "cdc_descriptors.h"
#include <stddef.h>
#define CDC_STRING_MAX_CHARS 63U
#define USB_LANGUAGE_EN_US 0x0409U
static const uint8_t g_configuration_descriptor[] = {
    9U,0x02U,75U,0U,2U,1U,0U,0x80U,50U,
    8U,0x0BU,0U,2U,0x02U,0x02U,0x01U,0U,
    9U,0x04U,0U,0U,1U,0x02U,0x02U,0x01U,0U,
    5U,0x24U,0x00U,0x10U,0x01U,
    5U,0x24U,0x01U,0x00U,1U,
    4U,0x24U,0x02U,0x02U,
    5U,0x24U,0x06U,0U,1U,
    7U,0x05U,CDC_ACM_EP_NOTIFICATION,0x03U,
    CDC_ACM_FS_NOTIFICATION_PACKET_SIZE,0U,16U,
    9U,0x04U,1U,0U,2U,0x0AU,0U,0U,0U,
    7U,0x05U,CDC_ACM_EP_DATA_OUT,0x02U,64U,0U,0U,
    7U,0x05U,CDC_ACM_EP_DATA_IN,0x02U,64U,0U,0U
};
static uint8_t g_string_descriptor[2U + CDC_STRING_MAX_CHARS * 2U];
static uint8_t g_device_descriptor[18U];
static uint16_t CDC_EncodeString(const char *source, uint8_t *out)
{
    uint16_t n = 0U;
    if (source == NULL) return 0U;
    while ((source[n] != '\0') && (n < CDC_STRING_MAX_CHARS)) {
        out[2U + 2U*n] = (uint8_t)source[n];
        out[3U + 2U*n] = 0U;
        n++;
    }
    out[0] = (uint8_t)(2U + 2U*n);
    out[1] = CDC_DESCRIPTOR_TYPE_STRING;
    return (uint16_t)(2U + 2U*n);
}
USB_Status_t CDC_Descriptors_Get(void *context, uint8_t type,
    uint8_t index, uint16_t language, const uint8_t **descriptor,
    uint16_t *length)
{
    const CDC_DescriptorIdentity_t *id = (const CDC_DescriptorIdentity_t *)context;
    const char *string = NULL;
    if ((id == NULL) || (descriptor == NULL) || (length == NULL))
        return USB_STATUS_INVALID_PARAM;
    *descriptor = NULL; *length = 0U;
    if (type == CDC_DESCRIPTOR_TYPE_DEVICE) {
        if (index != 0U) return USB_STATUS_UNSUPPORTED;
        g_device_descriptor[0]=18U; g_device_descriptor[1]=1U;
        g_device_descriptor[2]=0U; g_device_descriptor[3]=2U;
        g_device_descriptor[4]=0xEFU; g_device_descriptor[5]=2U;
        g_device_descriptor[6]=1U; g_device_descriptor[7]=64U;
        g_device_descriptor[8]=(uint8_t)id->vendor_id;
        g_device_descriptor[9]=(uint8_t)(id->vendor_id >> 8U);
        g_device_descriptor[10]=(uint8_t)id->product_id;
        g_device_descriptor[11]=(uint8_t)(id->product_id >> 8U);
        g_device_descriptor[12]=(uint8_t)id->device_release;
        g_device_descriptor[13]=(uint8_t)(id->device_release >> 8U);
        g_device_descriptor[14]=(id->manufacturer != NULL) ? 1U : 0U;
        g_device_descriptor[15]=(id->product != NULL) ? 2U : 0U;
        g_device_descriptor[16]=(id->serial_number != NULL) ? 3U : 0U;
        g_device_descriptor[17]=1U;
        *descriptor=g_device_descriptor; *length=18U;
        return USB_STATUS_OK;
    }
    if (type == CDC_DESCRIPTOR_TYPE_CONFIGURATION) {
        if (index != 0U) return USB_STATUS_UNSUPPORTED;
        *descriptor=g_configuration_descriptor;
        *length=(uint16_t)sizeof(g_configuration_descriptor);
        return USB_STATUS_OK;
    }
    if (type != CDC_DESCRIPTOR_TYPE_STRING) return USB_STATUS_UNSUPPORTED;
    if (index == 0U) {
        static const uint8_t languages[] = {4U,3U,0x09U,0x04U};
        *descriptor=languages; *length=sizeof(languages);
        return USB_STATUS_OK;
    }
    if (language != USB_LANGUAGE_EN_US) return USB_STATUS_UNSUPPORTED;
    if (index == 1U) string=id->manufacturer;
    else if (index == 2U) string=id->product;
    else if (index == 3U) string=id->serial_number;
    else return USB_STATUS_UNSUPPORTED;
    if (string == NULL) return USB_STATUS_UNSUPPORTED;
    *length=CDC_EncodeString(string,g_string_descriptor);
    *descriptor=g_string_descriptor;
    return USB_STATUS_OK;
}
