#ifndef BOARD_FIRMWARE_H
#define BOARD_FIRMWARE_H

#include "stm32g431xx.h"
#include "cdefs/cdefs.h"

/* ============================================================================
 * Logger UART Configuration
 * ========================================================================== */

#define LOG_USE_UART                 ENABLE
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
 * SWD Programmer Configuration
 * ========================================================================== */

/* SWD clock output */
#define SWD_SWCLK_PORT                      GPIOC
#define SWD_SWCLK_PIN                       13U

/* SWD bidirectional data */
#define SWD_SWDIO_PORT                      GPIOC
#define SWD_SWDIO_PIN                       14U

#define SWD_LINE_RESET_CYCLES               56U
#define SWD_TURNAROUND_CYCLES               1U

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

#endif /* BOARD_FIRMWARE_H */
