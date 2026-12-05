/**
 * @file usb_g431_fs.h
 * @brief STM32G431 USB FS device-controller backend.
 */
#ifndef USB_G431_FS_H
#define USB_G431_FS_H

#include "../usb_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The backend supports one USB device instance on the STM32G431 USB FS IP. */
const USB_HAL_Driver_t *USB_G431_FS_GetDriver(void);
void USB_G431_FS_DebugPoll(void);

#ifdef __cplusplus
}
#endif
#endif /* USB_G431_FS_H */
