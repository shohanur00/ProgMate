/**
 * @file    swd_types.h
 * @brief   Types shared by every SWD layer.
 *
 * Holds the status code returned by the protocol layer (swd_protocol),
 * the PHY layer (swd_phy) and the top-level driver (swd.c).
 */

#ifndef SWD_TYPES_H
#define SWD_TYPES_H


/**
 * @brief Status code shared by every SWD layer.
 *
 * Numeric values follow the declaration order, starting at 0.
 */
typedef enum
{
    SWD_STATUS_OK = 0,      /**< 0: Success.                                        */
    SWD_STATUS_WAIT,        /**< 1: Target answered WAIT, retries exhausted.        */
    SWD_STATUS_FAULT,       /**< 2: Target answered FAULT.                          */
    SWD_STATUS_NO_ACK,      /**< 3: ACK was 0x7, 0x0 or otherwise invalid.          */
    SWD_STATUS_PARITY,      /**< 4: Read data parity mismatch.                      */
    SWD_STATUS_TIMEOUT,     /**< 5: Polled condition did not occur in time.         */
    SWD_STATUS_INVALID_PARAM, /**< 6: Invalid function argument.                    */
    SWD_STATUS_HW_ERROR,      /**< 7: Hardware / PHY initialization failed.          */
    SWD_STATUS_VERIFY_FAIL,    /**< 8: Flash contents differ from requested image.      */
    SWD_STATUS_SOURCE_ERROR,   /**< 9: Firmware image storage read failed.              */
    SWD_STATUS_CRC_FAIL        /**< 10: Firmware image CRC does not match package.      */
} SWD_Status_t;

/* Backward-compatible alias; new code should use SWD_STATUS_INVALID_PARAM. */
#define SWD_STATUS_PARAM SWD_STATUS_INVALID_PARAM

#endif /* SWD_TYPES_H */