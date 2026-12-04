#ifndef BOARD_BOOTLOADER_H
#define BOARD_BOOTLOADER_H

#include "stm32g431xx.h"
#include "cdefs/cdefs.h"

/* ============================================================================
 * Bootloader LED Timing Configuration
 * ========================================================================== */

#define BL_LED_NOT_CONNECTED_BLINK_TIME     50U
#define BL_LED_PROGRAMMING_BLINK_TIME       20U
#define BL_LED_ERROR_BLINK_TIME            500U

/* ============================================================================
 * Bootloader Timeout Configuration
 * ========================================================================== */

#define BL_STARTUP_WAIT_TIME              5000U
#define BL_PROGRAMMING_TIMEOUT           20000U

/* ============================================================================
 * Logger UART Configuration
 * ========================================================================== */

#define LOG_USE_UART                 DISABLE
#define LOG_USE_FLASH                DISABLE
#define LOG_USE_USB                  DISABLE
#define LOG_USE_RTT                  DISABLE

#define LOG_UART_INSTANCE            3U
#define LOG_UART_BAUDRATE            115200U
#define LOG_UART_PARITY              UART_PARITY_NONE
#define LOG_UART_STOP_BITS           UART_STOPBITS_1

#if LOG_USE_UART == ENABLE
#define LOG_UART_TX_PORT             GPIOB
#define LOG_UART_TX_PIN              9U
#else
#define LOG_UART_TX_PORT             NULL
#define LOG_UART_TX_PIN              0
#endif

/* ============================================================================
 * Bootloader Transport Configuration
 * ========================================================================== */

#define BOOTLOADER_USE_UART                 ENABLE
#define BOOTLOADER_USE_USB                  DISABLE
#define BOOTLOADER_USE_OTA                  DISABLE

#define BOOTLOADER_UART_INSTANCE            3U
#define BOOTLOADER_UART_TX_ENABLE           ENABLE
#define BOOTLOADER_UART_TX_INTERRUPT        DISABLE
#define BOOTLOADER_UART_RX_ENABLE           ENABLE
#define BOOTLOADER_UART_RX_INTERRUPT        ENABLE
#define BOOTLOADER_UART_BAUDRATE            115200U
#define BOOTLOADER_UART_PARITY              UART_PARITY_NONE
#define BOOTLOADER_UART_STOP_BITS           UART_STOPBITS_1

#if BOOTLOADER_USE_UART == ENABLE
#define BOOTLOADER_UART_TX_PORT             GPIOB
#define BOOTLOADER_UART_TX_PIN              9U
#define BOOTLOADER_UART_RX_PORT             GPIOB
#define BOOTLOADER_UART_RX_PIN              11U
#else
#define BOOTLOADER_UART_TX_PORT             NULL
#define BOOTLOADER_UART_TX_PIN              9U
#define BOOTLOADER_UART_RX_PORT             NULL
#define BOOTLOADER_UART_RX_PIN              11U
#endif

#define BOOTLOADER_UART_DMA_TX_ENABLE       DISABLE
#define BOOTLOADER_UART_DMA_RX_ENABLE       DISABLE
#define BOOTLOADER_UART_DMA_TX_CHANNEL      1U
#define BOOTLOADER_UART_DMA_RX_CHANNEL      2U
#define BOOTLOADER_UART_DMA_TX_REQUEST      DISABLE
#define BOOTLOADER_UART_DMA_RX_REQUEST      DISABLE

/* ============================================================================
 * USB Full-Speed GPIO Configuration
 *
 * STM32G431 USB FS:
 *   PA11 -> USB_DM (D-), Alternate Function 10
 *   PA12 -> USB_DP (D+), Alternate Function 10
 *
 * These pins are configured in the common GPIO driver for both the
 * bootloader and application firmware builds.
 * ========================================================================== */

#define USB_DM_PORT                         GPIOA
#define USB_DM_PIN                          11U
#define USB_DP_PORT                         GPIOA
#define USB_DP_PIN                          12U
#define USB_GPIO_AF                         10U

/* ============================================================================
 * GPIO Configuration
 * ========================================================================== */

#define LED_PORT                            GPIOA
#define LED_PIN                             0U

#endif /* BOARD_BOOTLOADER_H */
