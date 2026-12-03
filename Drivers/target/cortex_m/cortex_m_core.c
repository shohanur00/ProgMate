/**
 * @file    cortex_m_core.c
 * @brief   Cortex-M core-control operations.
 */
#include <stdint.h>
#include <stdbool.h>
#include "cortex_m_core.h"
#include "../../swd/mem/swd_mem.h"
#include <stddef.h>


#define CORTEX_M_DHCSR_ADDR              0xE000EDF0UL
#define CORTEX_M_DHCSR_DBGKEY             0xA05F0000UL
#define CORTEX_M_DHCSR_C_DEBUGEN          (1UL << 0U)
#define CORTEX_M_DHCSR_C_HALT             (1UL << 1U)
#define CORTEX_M_DHCSR_S_HALT             (1UL << 17U)
#define CORTEX_M_HALT_POLL_LIMIT          100U

#define CORTEX_M_SCB_AIRCR_ADDR           0xE000ED0CUL
#define CORTEX_M_SCB_AIRCR_VECTKEY        0x05FA0000UL
#define CORTEX_M_SCB_AIRCR_SYSRESETREQ    (1UL << 2U)


SWD_Status_t CortexM_IsHalted(bool *halted)
{
    uint32_t dhcsr;
    SWD_Status_t status;

    if (halted == NULL)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    *halted = false;

    status = SWD_Mem_Read32(CORTEX_M_DHCSR_ADDR, &dhcsr);
    if (status != SWD_STATUS_OK)
    {
        return status;
    }

    *halted = ((dhcsr & CORTEX_M_DHCSR_S_HALT) != 0U);
    return SWD_STATUS_OK;
}


SWD_Status_t CortexM_Halt(void)
{
    const uint32_t value = CORTEX_M_DHCSR_DBGKEY |
                           CORTEX_M_DHCSR_C_DEBUGEN |
                           CORTEX_M_DHCSR_C_HALT;
    SWD_Status_t status;
    bool halted;
    uint32_t poll_count;

    status = SWD_Mem_Write32(CORTEX_M_DHCSR_ADDR, value);
    if (status != SWD_STATUS_OK)
    {
        return status;
    }

    for (poll_count = 0U; poll_count < CORTEX_M_HALT_POLL_LIMIT; poll_count++)
    {
        status = CortexM_IsHalted(&halted);
        if (status != SWD_STATUS_OK)
        {
            return status;
        }

        if (halted)
        {
            return SWD_STATUS_OK;
        }
    }

    return SWD_STATUS_TIMEOUT;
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
