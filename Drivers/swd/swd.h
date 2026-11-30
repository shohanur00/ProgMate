/**
 * @file    swd.h
 * @brief   SWD transfer engine.
 *
 * Connects swd_protocol (packet building and decoding) with swd_phy
 * (bits on the wire):
 *   - sends the packets built by the protocol layer through the PHY,
 *   - collects the answer,
 *   - hands it back to the protocol layer to decode.
 *
 * It also applies the WAIT retry and FAULT recovery policy.
 */

#ifndef SWD_H
#define SWD_H

#include <stdint.h>
#include <stdbool.h>

#include "swd_types.h"


/* ==========================================================================
 * Core API
 * ========================================================================== */

/**
 * @brief  Initialize the PHY.
 *
 * @retval SWD_STATUS_OK     PHY initialized.
 * @retval SWD_STATUS_PARAM  SWD_PHY_Init() reported failure.
 *
 * @note   The failure code is SWD_STATUS_PARAM, not SWD_STATUS_HW_ERROR.
 */
SWD_Status_t SWD_Init(void);

/**
 * @brief  Send the connect sequence to the target.
 *
 * Sends the connect sequence from swd_protocol through the PHY:
 * line reset, JTAG-to-SWD switch, line reset, idle.
 *
 * @return Always SWD_STATUS_OK. Nothing is read back, so a missing target
 *         is not detected here (read DPIDR afterwards to check).
 */
SWD_Status_t SWD_Connect(void);

/**
 * @brief  One full transaction with WAIT retry and FAULT recovery.
 *
 * Policy:
 *   - WAIT:  repeated up to 32 extra times (33 attempts in total, no delay
 *            between attempts), then SWD_STATUS_WAIT is returned.
 *   - FAULT: the sticky error flags are cleared by writing DP ABORT, then
 *            SWD_STATUS_FAULT is returned.
 *
 * @param[in]     ap    false = DP register, true = AP register.
 * @param[in]     read  true = read, false = write.
 * @param[in]     addr  Register address. Only bits [3:2] go on the wire.
 * @param[in,out] data  Read:  receives the value.
 *                      Write: holds the value to send.
 *                      Must not be NULL.
 *
 * @retval SWD_STATUS_OK      Transfer completed.
 * @retval SWD_STATUS_PARAM   @p data is NULL.
 * @retval SWD_STATUS_WAIT    Target kept answering WAIT, retries exhausted.
 * @retval SWD_STATUS_FAULT   Target answered FAULT.
 * @retval SWD_STATUS_NO_ACK  ACK was not valid.
 * @retval SWD_STATUS_PARITY  Read data parity mismatch.
 */
SWD_Status_t SWD_Transfer(bool ap, bool read, uint8_t addr, uint32_t *data);


/* ==========================================================================
 * Debug Port register access
 * ========================================================================== */

/**
 * @brief Read the Debug Port Identification Register (DPIDR, address 0x00).
 *
 * @param[out] idcode  Receives the 32-bit DP IDCODE. Must not be NULL.
 *
 * @retval SWD_STATUS_OK             Read completed.
 * @retval SWD_STATUS_INVALID_PARAM  @p idcode is NULL.
 * @retval other                     Any error status from SWD_Transfer().
 */
SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode);


/**
 * @brief Read a Debug Port register.
 *
 * @param[in]  address  DP register address.
 * @param[out] data     Receives the register value. Must not be NULL.
 *                      It is set to 0 before the read.
 *
 * @retval SWD_STATUS_OK             Read completed.
 * @retval SWD_STATUS_INVALID_PARAM  @p data is NULL.
 * @retval other                     Any error status from SWD_Transfer().
 */
SWD_Status_t SWD_ReadDPRegister(uint8_t address, uint32_t *data);


/**
 * @brief Write a Debug Port register.
 *
 * @param[in] address  DP register address.
 * @param[in] data     Value to write.
 *
 * @return SWD_STATUS_OK on success, otherwise an error status
 *         from SWD_Transfer().
 */
SWD_Status_t SWD_WriteDPRegister(uint8_t address, uint32_t data);


/**
 * @brief Read the Debug Port Identification Register.
 *
 * @note  Duplicate declaration of SWD_ReadDPIDCODE (see above).
 *
 * @param[out] idcode  Receives the DP IDCODE. Must not be NULL.
 *
 * @retval SWD_STATUS_OK             Read completed.
 * @retval SWD_STATUS_INVALID_PARAM  @p idcode is NULL.
 * @retval other                     Any error status from SWD_Transfer().
 */
SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode);


/* ==========================================================================
 * Power and reset control
 * ========================================================================== */

/**
 * @brief Request Debug and System power-up and wait for the acknowledges.
 *
 * Writes CDBGPWRUPREQ and CSYSPWRUPREQ to DP CTRL/STAT (address 0x04), then
 * reads CTRL/STAT up to 1000 times until both CDBGPWRUPACK and
 * CSYSPWRUPACK are set.
 *
 * @retval SWD_STATUS_OK       Both acknowledges received.
 * @retval SWD_STATUS_TIMEOUT  Acknowledges not seen within the poll limit.
 * @retval other               Any error status from the register write or read.
 */
SWD_Status_t SWD_RequestDebugSystemPower(void);


/**
 * @brief Hardware reset of the target (not implemented yet).
 *
 * @warning Empty stub: it does nothing and always returns SWD_STATUS_OK.
 *
 * @return Always SWD_STATUS_OK.
 */
SWD_Status_t SWD_TargetHardwareReset(void);


/**
 * @brief Request a system reset on the target.
 *
 * Writes VECTKEY | SYSRESETREQ to the Cortex-M AIRCR register (0xE000ED0C)
 * with SWD_Mem_Write32().
 *
 * @return SWD_STATUS_OK on success, otherwise an error status
 *         from SWD_Mem_Write32().
 */
SWD_Status_t SWD_RequestSystemReset(void);


/**
 * @brief Perform a line reset (currently not working, see warning).
 *
 * @warning The line reset code is commented out in swd.c. The function
 *          calls SWD_ReadDPIDCODE(NULL), which returns
 *          SWD_STATUS_INVALID_PARAM immediately. No line reset is sent, so
 *          this function always returns SWD_STATUS_INVALID_PARAM.
 *
 * @return Always SWD_STATUS_INVALID_PARAM.
 */
SWD_Status_t SWD_LineReset(void);


#endif /* SWD_H */