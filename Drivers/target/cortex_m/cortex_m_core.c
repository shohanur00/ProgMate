/**
 * @file    cortex_m_core.c
 * @brief   Cortex-M core-control operations.
 */
#include <stdint.h>
#include "cortex_m_core.h"
#include "../../swd/mem/swd_mem.h"

#define CORTEX_M_SCB_AIRCR_ADDR          0xE000ED0CUL
#define CORTEX_M_SCB_AIRCR_VECTKEY       0x05FA0000UL
#define CORTEX_M_SCB_AIRCR_SYSRESETREQ   (1UL << 2U)

SWD_Status_t CortexM_RequestSystemReset(void)
{
    const uint32_t reset_value = CORTEX_M_SCB_AIRCR_VECTKEY |
                                 CORTEX_M_SCB_AIRCR_SYSRESETREQ;

    return SWD_Mem_Write32(CORTEX_M_SCB_AIRCR_ADDR, reset_value);
}
