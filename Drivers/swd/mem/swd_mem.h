#ifndef SWD_MEM_H
#define SWD_MEM_H

/**
 * @file    swd_mem.h
 * @brief   Target memory access through the MEM-AP (32-bit accesses).
 *
 * Reads and writes the memory and peripheral registers of the target through
 * the SWD debug port. Everything above this layer (Flash driver, programming
 * engine, core halt/reset) uses these functions and never touches the AP
 * registers directly.
 *
 * Preconditions:
 *   1. DPIDR has been read (first access after the line reset).
 *   2. Debug and System power-up has been requested and acknowledged.
 *   3. SWD_Mem_Init() has been called once for the current connection.
 *
 * Behaviour that applies to all functions:
 *   - Only 32-bit accesses are supported.
 *   - AP reads and writes are posted by the debug port. These functions finish
 *     each access by reading DP RDBUFF, so an error is reported by the call
 *     that caused it, not by a later, unrelated call.
 *   - Not re-entrant: the MEM-AP registers are shared state. Do not call from
 *     an interrupt while a transfer is in progress.
 *   - Nothing here logs. Callers decide what to report.
 *
 * Common status codes (see swd_types.h for the complete list):
 *   SWD_STATUS_OK             access completed
 *   SWD_STATUS_INVALID_PARAM  NULL pointer, bad alignment, or address overflow
 *   other                     SWD transfer error (NO_ACK, WAIT, FAULT, PARITY ...)
 *                             passed through unchanged
 */

#include <stdint.h>
#include "../swd_types.h"


/**
 * @brief  Prepare the MEM-AP for 32-bit accesses.
 *
 * Selects AP bank 0 and writes CSW for 32-bit size with single address
 * auto-increment. Call once after every new connection (after power-up).
 *
 * The auto-increment setting stays active afterwards. This does not affect the
 * single-word functions, which load TAR before every access.
 */
SWD_Status_t SWD_Mem_Init(void);


/**
 * @brief  Read one 32-bit word.
 *
 * @param address  target address; must be 4-byte aligned
 * @param value    [out] word read; valid only when the status is OK
 *
 * @retval SWD_STATUS_INVALID_PARAM  value is NULL or address is not aligned or address is not aligned
 */
SWD_Status_t SWD_Mem_Read32(uint32_t address, uint32_t *value);


/**
 * @brief  Write one 32-bit word.
 *
 * @param address  target address; must be 4-byte aligned
 * @param value    word to write
 *
 * Returns after the write has been accepted by the target bus, so a bus error
 * is reported by this call.
 */
SWD_Status_t SWD_Mem_Write32(uint32_t address, uint32_t value);


/**
 * @brief  Read consecutive 32-bit words using TAR auto-increment.
 *
 * Much faster than calling SWD_Mem_Read32() in a loop. A request that crosses
 * a 1 KB boundary is split automatically, because auto-increment is only
 * guaranteed inside a 1 KB block.
 *
 * @param address  start address, must be 4-byte aligned
 * @param buffer   [out] receives 'words' words
 * @param words    number of words; 0 returns OK without any transfer
 *
 * @retval SWD_STATUS_INVALID_PARAM  buffer is NULL, address is not aligned, or the range would wrap past 0xFFFFFFFF
 *
 * On an error the buffer content is undefined.
 */
SWD_Status_t SWD_Mem_ReadBlock(uint32_t address, uint32_t *buffer, uint32_t words);


/**
 * @brief  Write consecutive 32-bit words using TAR auto-increment.
 *
 * A request that crosses a 1 KB boundary is split automatically. The words
 * of one chunk are written back to back, which the STM32G0 Flash controller
 * needs for its 64-bit programming.
 *
 * @param address  start address, must be 4-byte aligned
 * @param buffer   words to write
 * @param words    number of words; 0 returns OK without any transfer
 *
 * @retval SWD_STATUS_INVALID_PARAM  buffer is NULL, address is not aligned,
 *                                   or the range would wrap past 0xFFFFFFFF
 *
 * On an error part of the data may already have been written.
 */
SWD_Status_t SWD_Mem_WriteBlock(uint32_t address,
                                const uint32_t *buffer,
                                uint32_t words);

#endif /* SWD_MEM_H */