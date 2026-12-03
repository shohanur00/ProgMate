/**
 * @file    cortex_m_core.h
 * @brief   Cortex-M core-control operations implemented through MEM-AP.
 */
#ifndef CORTEX_M_CORE_H
#define CORTEX_M_CORE_H

#include <stdbool.h>
#include "../../swd/swd_types.h"

/**
 * @brief Check whether the target Cortex-M core is halted.
 * @param halted [out] true when DHCSR.S_HALT is set.
 * @return SWD status from the underlying memory read.
 */
SWD_Status_t CortexM_IsHalted(bool *halted);

/**
 * @brief Halt the target Cortex-M core and confirm the halted state.
 * @note Requires an initialized SWD connection and MEM-AP.
 * @return SWD_STATUS_TIMEOUT if the core does not halt within the poll limit.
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

/**
 * @brief Request a system reset while halted and wait for reset completion.
 * @return SWD_STATUS_TIMEOUT if reset completion cannot be confirmed.
 */
SWD_Status_t CortexM_ResetAndRun(void);

#endif /* CORTEX_M_CORE_H */
