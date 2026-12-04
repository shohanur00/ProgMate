/**
 * @file usb_config.h
 * @brief Compile-time limits for the portable USB device stack.
 *
 * Controller-specific FIFO and endpoint limits belong in the backend
 * configuration, not in this generic file.
 */

#ifndef USB_CONFIG_H
#define USB_CONFIG_H

#ifndef USB_DEVICE_MAX_ENDPOINTS
#define USB_DEVICE_MAX_ENDPOINTS       8U
#endif

#ifndef USB_DEVICE_MAX_CONFIGURATIONS
#define USB_DEVICE_MAX_CONFIGURATIONS  1U
#endif

#ifndef USB_DEVICE_USE_DYNAMIC_MEMORY
#define USB_DEVICE_USE_DYNAMIC_MEMORY  0U
#endif

#endif /* USB_CONFIG_H */
