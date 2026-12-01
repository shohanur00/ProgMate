/**
 * @file    swd_protocol.c
 * @brief   SWD protocol layer implementation.
 *
 * Builds request/data packets, decodes ACK and read data, and holds the
 * fixed connect sequence. Pure data: no hardware access, no PHY calls.
 * See swd_protocol.h for the public API.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "swd_protocol.h"


/* ==========================================================================
 * Protocol definitions
 * ========================================================================== */

/* ACK values (3 bits, LSB first). */
#define SWD_ACK_OK                  0x01U
#define SWD_ACK_WAIT                0x02U
#define SWD_ACK_FAULT               0x04U

/*
 * Request byte bit positions (LSB first on the wire):
 *
 *   bit:   0      1      2    3   4   5       6     7
 *   field: Start  APnDP  RnW  A2  A3  Parity  Stop  Park
 *   value: 1      -      -    -   -   -       0     1
 */
#define SWD_REQ_START               0x01U
#define SWD_REQ_APNDP_POS           1U
#define SWD_REQ_RNW_POS             2U
#define SWD_REQ_A2_POS              3U
#define SWD_REQ_A3_POS              4U
#define SWD_REQ_PARITY_POS          5U
#define SWD_REQ_STOP                0x00U       /* bit 6: Stop = 0 */
#define SWD_REQ_PARK                0x80U

/* Register address bits that go on the wire (A[3:2]). */
#define SWD_ADDR_WIRE_MASK          0x0CU

/* Connect sequence building blocks. */
#define SWD_LINE_RESET_WORD         0xFFFFFFFFUL    /* 32 clocks, SWDIO high */
#define SWD_JTAG_TO_SWD_SEQUENCE    0xE79EUL
#define SWD_JTAG_TO_SWD_BITS        16U
#define SWD_IDLE_AFTER_RESET_BITS   8U

/**
 * @brief Connect sequence table.
 *
 *   line reset (2 x 32 = 64 clocks, >= 50 required)
 *   JTAG-to-SWD switch
 *   line reset
 *   idle (SWDIO low)
 */
static const SWD_Sequence_t s_connect_sequence[] =
{
    { SWD_LINE_RESET_WORD,      32U                         },
    { SWD_LINE_RESET_WORD,      32U                         },
    { SWD_JTAG_TO_SWD_SEQUENCE, SWD_JTAG_TO_SWD_BITS        },
    { SWD_LINE_RESET_WORD,      32U                         },
    { SWD_LINE_RESET_WORD,      32U                         },
    { 0x00000000UL,             SWD_IDLE_AFTER_RESET_BITS   }
};


/* ==========================================================================
 * Private helpers
 * ========================================================================== */

/**
 * @brief  Compute the parity bit of a 32-bit value.
 *
 * Folds the value down to 4 bits, then looks the result up in the 16-bit
 * constant 0x6996, where each bit holds the parity of its own index.
 *
 * @param[in] value  Value to check.
 *
 * @return 1 if @p value has an odd number of set bits, otherwise 0.
 *         Sending this bit makes the total number of ones even.
 */
static uint8_t SWD_Protocol_Parity32(uint32_t value)
{
    value ^= value >> 16U;
    value ^= value >> 8U;
    value ^= value >> 4U;

    value &= 0x0FU;

    return (uint8_t)((0x6996U >> value) & 1U);
}


/**
 * @brief  Compute the request parity bit.
 *
 * Request parity covers APnDP, RnW, A2 and A3 only.
 *
 * @param[in] ap    true for AP access, false for DP access.
 * @param[in] read  true for read, false for write.
 * @param[in] addr  Register address (A2 = bit 2, A3 = bit 3).
 *
 * @return Parity bit (0 or 1).
 */
static uint8_t SWD_Protocol_RequestParity(bool ap, bool read, uint8_t addr)
{
    uint8_t a2 = (uint8_t)((addr >> 2) & 1U);
    uint8_t a3 = (uint8_t)((addr >> 3) & 1U);

    return (uint8_t)(((ap ? 1U : 0U) ^ (read ? 1U : 0U) ^ a2 ^ a3) & 1U);
}


/* ==========================================================================
 * Packet building
 * ========================================================================== */

/**
 * @brief  Serialize a request into the 8-bit word that is sent LSB first.
 *
 * Bit order is set explicitly with shifts (no bitfields), so it does not
 * depend on the compiler.
 *
 *   Start(1) APnDP RnW A2 A3 Parity Stop(0) Park(1), LSB first.
 *
 * @param[in] req  Request to serialize. Must not be NULL.
 *
 * @return 8-bit request word.
 */
uint8_t SWD_Protocol_PackRequest(const SWD_Request_t *req)
{
    uint8_t a2 = (uint8_t)((req->addr >> 2) & 1U);
    uint8_t a3 = (uint8_t)((req->addr >> 3) & 1U);

    return (uint8_t)(SWD_REQ_START |
                     ((req->ap   ? 1U : 0U) << SWD_REQ_APNDP_POS)   |
                     ((req->read ? 1U : 0U) << SWD_REQ_RNW_POS)     |
                     (a2                    << SWD_REQ_A2_POS)      |
                     (a3                    << SWD_REQ_A3_POS)      |
                     ((req->parity & 1U)    << SWD_REQ_PARITY_POS)  |
                     SWD_REQ_STOP |
                     SWD_REQ_PARK);
}


/**
 * @brief  Build the packet to send for one transfer.
 *
 * The address is masked to A[3:2]. For reads, data and data parity are
 * set to 0; for writes, the data parity is computed from @p data.
 *
 * @param[in]  ap    true for AP access, false for DP access.
 * @param[in]  read  true for read, false for write.
 * @param[in]  addr  Register address.
 * @param[in]  data  Data word to write (ignored for reads).
 * @param[out] tx    Packet to fill.
 *
 * @retval SWD_STATUS_OK     Packet built.
 * @retval SWD_STATUS_INVALID_PARAM  @p tx is NULL.
 */
SWD_Status_t SWD_Protocol_BuildPacket(bool ap, bool read, uint8_t addr,
                                      uint32_t data, SWD_TxPacket_t *tx)
{
    if (tx == NULL)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    tx->request.ap     = ap;
    tx->request.read   = read;
    tx->request.addr   = (uint8_t)(addr & SWD_ADDR_WIRE_MASK);
    tx->request.parity = SWD_Protocol_RequestParity(ap, read, addr);

    tx->data        = read ? 0U : data;
    tx->data_parity = read ? 0U : SWD_Protocol_Parity32(data);

    return SWD_STATUS_OK;
}


/* ==========================================================================
 * Packet decoding
 * ========================================================================== */

/**
 * @brief  Decode the raw 3-bit ACK.
 *
 * @param[in] ack  Raw 3-bit ACK from the target.
 *
 * @retval SWD_STATUS_OK      ACK is OK.
 * @retval SWD_STATUS_WAIT    ACK is WAIT.
 * @retval SWD_STATUS_FAULT   ACK is FAULT.
 * @retval SWD_STATUS_NO_ACK  Any other value (0x7, 0x0, others).
 */
SWD_Status_t SWD_Protocol_DecodeAck(uint8_t ack)
{
    switch (ack)
    {
        case SWD_ACK_OK:    return SWD_STATUS_OK;
        case SWD_ACK_WAIT:  return SWD_STATUS_WAIT;
        case SWD_ACK_FAULT: return SWD_STATUS_FAULT;
        default:            return SWD_STATUS_NO_ACK;   /* 0x7, 0x0, others */
    }
}


/**
 * @brief  Tell whether this ACK is followed by a data phase.
 *
 * @param[in] ack  Raw 3-bit ACK from the target.
 *
 * @retval true   ACK is OK, a data phase follows.
 * @retval false  Any other ACK, no data phase.
 */
bool SWD_Protocol_AckHasDataPhase(uint8_t ack)
{
    return (ack == SWD_ACK_OK);
}


/**
 * @brief  Check a received packet.
 *
 * Steps:
 *   1. Decode the ACK. Anything other than OK is returned as is.
 *   2. For reads, check the data parity.
 *   3. For reads, copy the data to @p data (if @p data is not NULL).
 *
 * For writes only the ACK is checked.
 *
 * @param[in]  read  true if the transfer was a read.
 * @param[in]  rx    Raw packet received from the target.
 * @param[out] data  Receives the data word on success. May be NULL.
 *
 * @retval SWD_STATUS_OK      ACK is OK and, for reads, parity is correct.
 * @retval SWD_STATUS_INVALID_PARAM   @p rx is NULL.
 * @retval SWD_STATUS_WAIT    ACK is WAIT.
 * @retval SWD_STATUS_FAULT   ACK is FAULT.
 * @retval SWD_STATUS_NO_ACK  ACK is not a valid value.
 * @retval SWD_STATUS_PARITY  Read data parity does not match.
 */
SWD_Status_t SWD_Protocol_DecodePacket(bool read, const SWD_RxPacket_t *rx,
                                       uint32_t *data)
{
    SWD_Status_t status;

    if (rx == NULL)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    status = SWD_Protocol_DecodeAck(rx->ack);
    if (status != SWD_STATUS_OK)
    {
        return status;
    }

    if (read)
    {
        if (SWD_Protocol_Parity32(rx->data) != rx->data_parity)
        {
            return SWD_STATUS_PARITY;
        }

        if (data != NULL)
        {
            *data = rx->data;
        }
    }

    return SWD_STATUS_OK;
}


/* ==========================================================================
 * Fixed sequences
 * ========================================================================== */

/**
 * @brief  Get the connect sequence.
 *
 * @param[out] count  Receives the number of entries in the table.
 *                    May be NULL, in which case it is not written.
 *
 * @return Pointer to the static connect sequence table.
 */
const SWD_Sequence_t *SWD_Protocol_GetConnectSequence(uint8_t *count)
{
    if (count != NULL)
    {
        *count = (uint8_t)(sizeof(s_connect_sequence) / sizeof(s_connect_sequence[0]));
    }

    return s_connect_sequence;
}