/**
 * @file    cortex_m_core.h
 * @brief   Cortex-M core-control operations implemented through MEM-AP.
 */
#ifndef CORTEX_M_CORE_H
#define CORTEX_M_CORE_H

#include "../../swd/swd_types.h"

/**
 * @brief Halt the target Cortex-M core through DHCSR.
 * @note Requires an initialized SWD connection and MEM-AP.
 * @return SWD status from the underlying memory write.
 */
SWD_Status_t CortexM_Halt(void);

/**
 * @brief Release the target core from debug state through DHCSR.
 * @note Clears C_DEBUGEN and C_HALT; requires an initialized SWD connection and MEM-AP.
 * @return SWD status from the underlying memory write.
 */
SWD_Status_t CortexM_Run(void);

/**
 * @brief Request a system reset through the Cortex-M SCB AIRCR register.
 * @note Requires an initialized SWD connection and MEM-AP.
 * @return SWD status from the underlying memory write.
 */
SWD_Status_t CortexM_RequestSystemReset(void);

#endif /* CORTEX_M_CORE_H */
