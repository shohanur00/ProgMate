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
#define CORTEX_M_DHCSR_S_RESET_ST         (1UL << 25U)
#define CORTEX_M_HALT_POLL_LIMIT          100U
#define CORTEX_M_RESET_POLL_LIMIT        1000000U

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


/* Request reset while halted, then wait until DHCSR reports reset completion. */
SWD_Status_t CortexM_ResetAndRun(void)
{
    SWD_Status_t status;
    uint32_t dhcsr = 0U;
    uint32_t poll_count;
    bool reset_seen = false;
    bool halted = false;

    /* Clear any stale sticky S_RESET_ST indication before issuing reset. */
    status = SWD_Mem_Read32(CORTEX_M_DHCSR_ADDR, &dhcsr);
    if (status != SWD_STATUS_OK) { return status; }

    status = CortexM_IsHalted(&halted);
    if (status != SWD_STATUS_OK) { return status; }
    if (!halted) { return SWD_STATUS_FAULT; }

    status = CortexM_RequestSystemReset();
    if (status != SWD_STATUS_OK) { return status; }

    /*
     * S_RESET_ST is sticky and clears on read. Seeing it set and then clear
     * proves that reset occurred and is no longer in progress. The poll limit
     * also bounds failure if the target never acknowledges the reset.
     */
    for (poll_count = 0U; poll_count < CORTEX_M_RESET_POLL_LIMIT; poll_count++)
    {
        status = SWD_Mem_Read32(CORTEX_M_DHCSR_ADDR, &dhcsr);
        if (status != SWD_STATUS_OK) { return status; }

        if ((dhcsr & CORTEX_M_DHCSR_S_RESET_ST) != 0U)
        {
            reset_seen = true;
        }
        else if (reset_seen)
        {
            break;
        }
    }

    if (!reset_seen || (poll_count >= CORTEX_M_RESET_POLL_LIMIT))
    {
        return SWD_STATUS_TIMEOUT;
    }

    /* A system reset normally clears C_HALT; release explicitly if still halted. */
    status = CortexM_IsHalted(&halted);
    if (status != SWD_STATUS_OK) { return status; }
    if (halted)
    {
        status = CortexM_Run();
        if (status != SWD_STATUS_OK) { return status; }

        status = CortexM_IsHalted(&halted);
        if (status != SWD_STATUS_OK) { return status; }
        if (halted) { return SWD_STATUS_TIMEOUT; }
    }

    return SWD_STATUS_OK;
}
