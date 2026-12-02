/**
 * @file    cortex_m_core.c
 * @brief   Cortex-M core-control operations.
 */
#include <stdint.h>
#include "cortex_m_core.h"
#include "../../swd/mem/swd_mem.h"

#define CORTEX_M_DHCSR_ADDR              0xE000EDF0UL
#define CORTEX_M_DHCSR_DBGKEY             0xA05F0000UL
#define CORTEX_M_DHCSR_C_DEBUGEN          (1UL << 0U)
#define CORTEX_M_DHCSR_C_HALT             (1UL << 1U)

#define CORTEX_M_SCB_AIRCR_ADDR           0xE000ED0CUL
#define CORTEX_M_SCB_AIRCR_VECTKEY        0x05FA0000UL
#define CORTEX_M_SCB_AIRCR_SYSRESETREQ    (1UL << 2U)


SWD_Status_t CortexM_Halt(void)
{
    const uint32_t value = CORTEX_M_DHCSR_DBGKEY |
                           CORTEX_M_DHCSR_C_DEBUGEN |
                           CORTEX_M_DHCSR_C_HALT;

    return SWD_Mem_Write32(CORTEX_M_DHCSR_ADDR, value);
}


SWD_Status_t CortexM_Run(void)
{
    /* Clear C_DEBUGEN and C_HALT to release the core from debug state. */
    return SWD_Mem_Write32(CORTEX_M_DHCSR_ADDR, CORTEX_M_DHCSR_DBGKEY);
}


SWD_Status_t CortexM_RequestSystemReset(void)
{
    const uint32_t reset_value = CORTEX_M_SCB_AIRCR_VECTKEY |
                                 CORTEX_M_SCB_AIRCR_SYSRESETREQ;

    return SWD_Mem_Write32(CORTEX_M_SCB_AIRCR_ADDR, reset_value);
}
