#include "firmware.h"
#include "stm32g431xx.h"

#include "systemclock/systemclock.h"
#include "gpio/gpio.h"
#include "timecore/timecore.h"
#include "logger/frontend/logger.h"
#include "version.h"
#include "usb/usb_device_app.h"

static uint8_t g_led_timer;
static uint8_t g_usb_device_ready;

void Firmware_Setup(void)
{
    USB_Status_t usb_status;

    SystemClock_Init();
    GPIO_Init();
    TimeCore_Init();
    LOG_Init();

    LOG_INFO(LOG_MODULE_SYSTEM, "SYSCLK: %lu Hz",
             (unsigned long)SystemClock_GetFrequency());
    LOG_INFO(LOG_MODULE_SYSTEM,
             "CLOCK CR=%08lX CFGR=%08lX PLLCFGR=%08lX PWR_SR1=%08lX",
             (unsigned long)RCC->CR,
             (unsigned long)RCC->CFGR,
             (unsigned long)RCC->PLLCFGR,
             (unsigned long)PWR->SR1);
    /* USB_G431_Init owns USB48 clock setup; do not reset/reconfigure CRS here. */

    Version_LOG();

    g_led_timer = TimeCore_CreateTimer(1000U);
    TimeCore_StartTimer(g_led_timer);

    /*
     * USB must be initialized immediately during startup.
     * Do not run blocking SWD target-programming tests here: they delay USB
     * enumeration and prevent the host from detecting the device promptly.
     * SWD programming should be started later through the USB command path.
     */
    usb_status = USB_DeviceApp_Init();
    g_usb_device_ready = (usb_status == USB_STATUS_OK) ? 1U : 0U;

    /*
     * Capture the clock state AFTER the USB HAL configured HSI48 + CRS.
     * This distinguishes "HSI48 ready" from the selected USB clock source
     * and confirms that USB-SOF clock recovery is actually enabled.
     */
    LOG_INFO(LOG_MODULE_SYSTEM,
             "USB48 STATE CRRCR=%08lX CCIPR=%08lX CRS_CR=%08lX CRS_CFGR=%08lX",
             (unsigned long)RCC->CRRCR,
             (unsigned long)RCC->CCIPR,
             (unsigned long)CRS->CR,
             (unsigned long)CRS->CFGR);

    if (g_usb_device_ready == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB init failed: %u",
                  (uint32_t)usb_status);
    }
    else
    {
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB: device stack started; waiting for host enumeration");
    }
}

void Firmware_Loop(void)
{
    if (TimeCore_ContinousExpiredEvent(g_led_timer))
    {
        GPIO_Toggle(GPIO_LED);
    }

    if (g_usb_device_ready != 0U)
    {
        USB_DeviceApp_Poll();
    }

    TimeCore_MainLoop();
    LOG_MainLoop(TimeCore_GetTick());
}
