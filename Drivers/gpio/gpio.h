/**
 * @file gpio.h
 * @brief GPIO - General Purpose Input/Output Driver
 * @details Provides a hardware-abstraction layer for GPIO pin management
 *          across different MCU families. Supports pin configuration,
 *          state control, and runtime reconfiguration through ioctl commands.
 *          All physical port/pin mappings are isolated in the BSP layer
 *          (board_gpio.h/.c), keeping application code MCU-independent.
 *
 * @section Features
 *   - Logical pin naming (application uses symbolic names only)
 *   - Flexible pin configuration (mode, pull, speed, output type, alternate function)
 *   - Runtime pin reconfiguration via ioctl interface
 *   - Fast hot-path operations (read, write, toggle) via dedicated functions
 *   - Support for input, output, alternate, and analog modes
 *   - Configurable pull resistors and output drive characteristics
 *   - Pin locking capability for write-protection
 *
 * @author [Md. Shohanur Rahman]
 * @version 1.0.0
 * @date [09/09/2026]
 * @github [https://github.com/shohanur00/G4_Core_Lib/tree/main/Drivers/gpio]
 * @linkedIn [https://www.linkedin.com/in/engr-shohanur-rahman-181a69250/]
 * @copyright [Copyright All rights reserved]
 */

#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>

/* ============================================================
 * GPIO - Logical Pin Names
 * ============================================================
 * Application code refers to pins only by these names. Physical
 * port/pin mappings are defined by the selected BSP board file.
 * ============================================================ */

#pragma USER start

typedef enum
{
    GPIO_LED,
    LOG_UART_TX,
    BOOTLOADER_UART_TX,
    BOOTLOADER_UART_RX,
    SWD_SWCLK,
    SWD_SWDIO,
    USB_DM,
    USB_DP,

    GPIO_COUNT

} GPIO_Name_t;

#pragma USER END

/* ============================================================
 * GPIO - Pin State
 * ============================================================ */

typedef enum
{
    GPIO_LOW = 0U,
    GPIO_HIGH

} GPIO_State_t;

/* ============================================================
 * GPIO - Mode
 * ============================================================ */

typedef enum
{
    GPIO_MODE_INPUT = 0U,
    GPIO_MODE_OUTPUT,
    GPIO_MODE_ALTERNATE,
    GPIO_MODE_ANALOG

} GPIO_Mode_t;

/* ============================================================
 * GPIO - Pull Configuration
 * ============================================================ */

typedef enum
{
    GPIO_PULL_NONE = 0U,
    GPIO_PULL_UP,
    GPIO_PULL_DOWN

} GPIO_Pull_t;

/* ============================================================
 * GPIO - Output Speed
 * ============================================================ */

typedef enum
{
    GPIO_SPEED_VERY_LOW = 0U,
    GPIO_SPEED_LOW,
    GPIO_SPEED_HIGH,
    GPIO_SPEED_VERY_HIGH

} GPIO_Speed_t;

/* ============================================================
 * GPIO - Output Type
 * ============================================================ */

typedef enum
{
    GPIO_OUTPUT_PUSH_PULL = 0U,
    GPIO_OUTPUT_OPEN_DRAIN

} GPIO_OutputType_t;

/* ============================================================
 * GPIO - Configuration Structure
 * ============================================================ */

typedef struct
{
    GPIO_Mode_t         mode;
    GPIO_Pull_t         pull;
    GPIO_Speed_t        speed;
    GPIO_OutputType_t   output_type;
    uint8_t             alternate_function;
    GPIO_State_t        initial_state;

} GPIO_Config_t;

/* ============================================================
 * GPIO - Ioctl Commands
 * ============================================================ */

typedef enum
{
    GPIO_IOCTL_SET_MODE = 0U,
    GPIO_IOCTL_SET_PULL,
    GPIO_IOCTL_SET_SPEED,
    GPIO_IOCTL_SET_OUTPUT_TYPE,
    GPIO_IOCTL_SET_ALTERNATE_FUNC,
    GPIO_IOCTL_LOCK

} GPIO_IoctlCmd_t;

/* ============================================================
 * Public API
 * ============================================================ */

void GPIO_Init(void);
void GPIO_DeInit(void);

void GPIO_Write(GPIO_Name_t name, GPIO_State_t state);
GPIO_State_t GPIO_Read(GPIO_Name_t name);
void GPIO_Toggle(GPIO_Name_t name);

void GPIO_Ioctl(GPIO_Name_t name, GPIO_IoctlCmd_t cmd, const void *arg);

#endif /* GPIO_H */
