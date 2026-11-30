/**
 * @file    swd_protocol.h
 * @brief   SWD protocol layer: packet building, packet decoding, constants
 *          and fixed sequences.
 *
 * This layer is pure data. It:
 *   - builds the packet the host has to send,
 *   - decodes the packet received from the target,
 *   - defines every protocol constant and fixed sequence.
 *
 * It never touches hardware and never calls swd_phy.
 * swd.c is responsible for carrying the packets to the PHY.
 *
 * Typical flow (done by swd.c):
 *   1. SWD_Protocol_BuildPacket()   -> SWD_TxPacket_t
 *   2. PHY sends the request (and write data, if any)
 *   3. PHY fills SWD_RxPacket_t with ACK (and read data, if any)
 *   4. SWD_Protocol_DecodePacket()  -> SWD_Status_t + data
 */

#ifndef SWD_PROTOCOL_H
#define SWD_PROTOCOL_H

#include <stdint.h>
#include <stdbool.h>

#include "../swd_types.h"


/* ==========================================================================
 * Protocol constants
 * ========================================================================== */

/** Number of bits in the request phase (Start, APnDP, RnW, A2, A3, Parity, Stop, Park). */
#define SWD_PROTOCOL_REQUEST_BITS           8U

/** Number of bits in the ACK phase. */
#define SWD_PROTOCOL_ACK_BITS               3U

/** Number of bits in the data phase. */
#define SWD_PROTOCOL_DATA_BITS              32U

/** Number of bits in a parity field (request parity or data parity). */
#define SWD_PROTOCOL_PARITY_BITS            1U

/** Idle clocks (SWDIO low) sent after every transfer. */
#define SWD_PROTOCOL_IDLE_AFTER_TRANSFER    8U          //8U before

/** DP ABORT register address. */
#define SWD_PROTOCOL_DP_ABORT_ADDR          0x00U

/** Value written to DP ABORT to clear the sticky error flags. */
#define SWD_PROTOCOL_ABORT_CLEAR_STICKY     0x0000001EUL


/* ==========================================================================
 * Types
 * ========================================================================== */

/**
 * @brief Request fields.
 *
 * Start, Stop and Park are fixed bits, so they are not stored here.
 */
typedef struct
{
    bool    ap;         /**< APnDP: false = DP, true = AP.                    */
    bool    read;       /**< RnW:   true = read, false = write.               */
    uint8_t addr;       /**< Register address. Bits [3:2] go on the wire.     */
    uint8_t parity;     /**< Parity over APnDP, RnW, A2, A3.                  */
} SWD_Request_t;

/**
 * @brief Packet sent by the host.
 */
typedef struct
{
    SWD_Request_t request;      /**< Request phase fields.                    */
    uint32_t      data;         /**< Data word (write only).                  */
    uint8_t       data_parity;  /**< Data parity bit (write only).            */
} SWD_TxPacket_t;

/**
 * @brief Packet received from the target.
 *
 * Raw, not yet decoded. Use SWD_Protocol_DecodePacket() to check it.
 */
typedef struct
{
    uint8_t  ack;           /**< Raw 3-bit ACK.                               */
    uint32_t data;          /**< Data word (read, ACK OK only).               */
    uint8_t  data_parity;   /**< Data parity bit (read, ACK OK only).         */
} SWD_RxPacket_t;

/**
 * @brief One raw bit field of a fixed sequence, sent LSB first.
 */
typedef struct
{
    uint32_t value;         /**< Bit pattern to send.                         */
    uint8_t  bits;          /**< Number of bits to send, 1..32.               */
} SWD_Sequence_t;


/* ==========================================================================
 * Packet building
 * ========================================================================== */

/**
 * @brief  Build the packet to send for one transfer.
 *
 * Fills the request fields (including request parity) and, for writes,
 * the data word and its parity.
 *
 * @param[in]  ap    true for an AP access, false for a DP access.
 * @param[in]  read  true for a read, false for a write.
 * @param[in]  addr  Register address (bits [3:2] are used on the wire).
 * @param[in]  data  Data word to write. Ignored for reads.
 * @param[out] tx    Packet to fill.
 *
 * @return SWD_Status_t status code (see swd_types.h).
 */
SWD_Status_t SWD_Protocol_BuildPacket(bool ap, bool read, uint8_t addr,
                                      uint32_t data, SWD_TxPacket_t *tx);

/**
 * @brief  Serialize a request into the 8-bit word that is sent LSB first.
 *
 * Adds the fixed Start, Stop and Park bits around the fields stored
 * in SWD_Request_t.
 *
 * @param[in] req  Request to serialize.
 *
 * @return 8-bit request word, ready to be sent LSB first.
 */
uint8_t SWD_Protocol_PackRequest(const SWD_Request_t *req);


/* ==========================================================================
 * Packet decoding
 * ========================================================================== */

/**
 * @brief  Decode the raw 3-bit ACK.
 *
 * @param[in] ack  Raw 3-bit ACK from the target.
 *
 * @return Status for OK, WAIT, FAULT or NO_ACK.
 */
SWD_Status_t SWD_Protocol_DecodeAck(uint8_t ack);

/**
 * @brief  Tell whether this ACK is followed by a data phase.
 *
 * @param[in] ack  Raw 3-bit ACK from the target.
 *
 * @retval true   Data phase follows (ACK OK only).
 * @retval false  No data phase.
 */
bool SWD_Protocol_AckHasDataPhase(uint8_t ack);

/**
 * @brief  Check a received packet.
 *
 * Checks the ACK and, for reads, the data parity. On success the data
 * word is copied to @p data.
 *
 * @param[in]  read  true if the transfer was a read.
 * @param[in]  rx    Raw packet received from the target.
 * @param[out] data  Receives the data word on success.
 *
 * @return SWD_Status_t status code (see swd_types.h).
 */
SWD_Status_t SWD_Protocol_DecodePacket(bool read, const SWD_RxPacket_t *rx,
                                       uint32_t *data);


/* ==========================================================================
 * Fixed sequences
 * ========================================================================== */

/**
 * @brief  Get the connect sequence.
 *
 * The sequence is: line reset, JTAG-to-SWD switch, line reset, idle.
 *
 * @param[out] count  Receives the number of entries in the table.
 *
 * @return Pointer to the sequence table.
 */
const SWD_Sequence_t *SWD_Protocol_GetConnectSequence(uint8_t *count);


#endif /* SWD_PROTOCOL_H */