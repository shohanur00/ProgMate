#include "firmware.h"
#include "stm32g431xx.h"
#include "swd/physical_layer/swd_phy.h"
#include "systemclock/systemclock.h"
#include "gpio/gpio.h"
#include "board.h"
#include "timecore/timecore.h"
#include "logger/frontend/logger.h"
#include "version.h"
#include "swd/physical_layer/swd_phy.h"
#include "swd/swd.h"
#include "target/cortex_m/cortex_m_core.h"
#include "swd/test/swd_test.h"
#include <stdbool.h>
#include "swd/test/swd_flash_test.h"
#include "swd/test/swd_program_test.h"
#include "usb/usb_device_app.h"


/* --------------------------------------------------------------------------
 * Firmware Setup
 * -------------------------------------------------------------------------- */

static uint8_t LED_timer; // Define the GPIO pin for the LED    
static uint8_t Target_Reset_timer; // Define the GPIO pin for the LED reset timer
static uint8_t usb_device_ready;

void Firmware_Setup(void)
{
    SystemClock_Init();

    GPIO_Init();

    TimeCore_Init();

    LOG_Init();

    Version_LOG();

    /*
     * Keep the USB pull-up disconnected while startup SWD operations run.
     * The host must not begin enumeration until firmware setup has finished
     * its blocking target-programming work and can service USB promptly.
     */
    LED_timer = TimeCore_CreateTimer(200);
    Target_Reset_timer = TimeCore_CreateTimer(15000);

    TimeCore_SetDurationSecurely(LED_timer, 1000);

    TimeCore_StartTimer(LED_timer);
    TimeCore_StartTimer(Target_Reset_timer);

    CortexM_RequestSystemReset();
    SWD_TestProgramImage();  // STM32G030F6P6 package-based program + verify test.
    // SWD_FlashTestImageF4();  // STM32F401RCT6 package-based program + verify test./

    /* Connect USB only after all blocking startup work is complete. */
    usb_device_ready = (USB_DeviceApp_Init() == USB_STATUS_OK) ? 1U : 0U;
 
}

/* --------------------------------------------------------------------------
 * Firmware Loop
 * -------------------------------------------------------------------------- */

void Firmware_Loop(void)
{
    /* Firmware main loop */
    static bool state = false;
    uint32_t dpidcode;

    if(TimeCore_ContinousExpiredEvent(LED_timer))
    {
        GPIO_Toggle(GPIO_LED); // Toggle the LED state
        // SWD_ReadDPIDCODE(&dpidcode); // Read the DPIDCODE from the SWD interface
        // LOG_INFO(LOG_MODULE_SWD,"DPIDCODE: 0x%X", dpidcode); // Log the DPIDCODE value
        // SWD_TestReadDPIDCODE();
        // SWD_TestDPRegisters();
        // SWD_TestDebugSystemPower(); 
        // SWD_FlashTestAll();
        // SWD_TestFlashProgram();
        // SWD_FlashTestSafe();
        // CortexM_RequestSystemReset();
    }

    if(TimeCore_ContinousExpiredEvent(Target_Reset_timer))
    {
        
    }

    if (usb_device_ready != 0U)
    {
        USB_DeviceApp_Poll();
    }

    TimeCore_MainLoop();                                    // Call the main loop function for time-based tasks
    LOG_MainLoop(TimeCore_GetTick());
    
}