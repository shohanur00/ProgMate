/**
 * @file    swd.c
 * @brief   SWD transfer engine. See swd.h for the API description.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "swd.h"
#include "swd_types.h"
#include "physical_layer/swd_phy.h"
#include "protocol/swd_protocol.h"
#include "mem/swd_mem.h"



/* --------------------------------------------------------------------------
 * Policy
 * -------------------------------------------------------------------------- */

#define SWD_WAIT_RETRIES                 32U
#define SWD_POWERUP_TIMEOUT_POLLS        1000U


/* --------------------------------------------------------------------------
 * DP CTRL/STAT register definitions
 * -------------------------------------------------------------------------- */

#define SWD_DP_REG_CTRL_STAT             0x04U

#define SWD_CTRL_STAT_CDBGPWRUPREQ       (1UL << 28U)
#define SWD_CTRL_STAT_CDBGPWRUPACK       (1UL << 29U)

#define SWD_CTRL_STAT_CSYSPWRUPREQ       (1UL << 30U)
#define SWD_CTRL_STAT_CSYSPWRUPACK       (1UL << 31U)

#define SWD_CTRL_STAT_POWER_REQ_MASK     \
    (SWD_CTRL_STAT_CDBGPWRUPREQ | SWD_CTRL_STAT_CSYSPWRUPREQ)

#define SWD_CTRL_STAT_POWER_ACK_MASK     \
    (SWD_CTRL_STAT_CDBGPWRUPACK | SWD_CTRL_STAT_CSYSPWRUPACK)


/* --------------------------------------------------------------------------
 * Cortex-M system reset definitions
 * -------------------------------------------------------------------------- */

#define SWD_SCB_AIRCR_ADDR               0xE000ED0CU
#define SWD_SCB_AIRCR_VECTKEY            0x05FA0000UL
#define SWD_SCB_AIRCR_SYSRESETREQ        (1UL << 2U)


/* --------------------------------------------------------------------------
 * Private
 * -------------------------------------------------------------------------- */

/*
 * One transaction, no retry.
 *
 * Read :  REQ -> TRN -> ACK -> DATA -> PARITY -> TRN -> idle
 * Write:  REQ -> TRN -> ACK -> TRN -> DATA -> PARITY -> idle
 * Not OK: REQ -> TRN -> ACK -> TRN -> idle   (no data phase)
 */
static SWD_Status_t SWD_TransferOnce(bool ap, bool read,
                                     uint8_t addr, uint32_t *data)
{
    SWD_TxPacket_t tx;
    SWD_RxPacket_t rx;
    uint32_t write_value = ((!read) && (data != NULL)) ? *data : 0U;

    rx.ack         = 0U;
    rx.data        = 0U;
    rx.data_parity = 0U;

    /* Protocol: build the packet. */
    (void)SWD_Protocol_BuildPacket(ap, read, addr, write_value, &tx);

    /* PHY: send the request, then the target takes the line. */
    SWD_PHY_WriteBits(SWD_Protocol_PackRequest(&tx.request),
                      SWD_PROTOCOL_REQUEST_BITS);
    SWD_PHY_TurnaroundToTarget();

    rx.ack = (uint8_t)SWD_PHY_ReadBits(SWD_PROTOCOL_ACK_BITS);

    if (!SWD_Protocol_AckHasDataPhase(rx.ack))
    {
        SWD_PHY_TurnaroundToHost();
    }
    else if (tx.request.read)
    {
        rx.data        = SWD_PHY_ReadBits(SWD_PROTOCOL_DATA_BITS);
        rx.data_parity = (uint8_t)SWD_PHY_ReadBits(SWD_PROTOCOL_PARITY_BITS);
        SWD_PHY_TurnaroundToHost();
    }
    else
    {
        SWD_PHY_TurnaroundToHost();
        SWD_PHY_WriteBits(tx.data, SWD_PROTOCOL_DATA_BITS);
        SWD_PHY_WriteBits(tx.data_parity, SWD_PROTOCOL_PARITY_BITS);
    }

    SWD_PHY_WriteBits(0U, SWD_PROTOCOL_IDLE_AFTER_TRANSFER);

    /* Protocol: decode what came back. */
    return SWD_Protocol_DecodePacket(tx.request.read, &rx, data);
}


/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Init(void)
{
    return SWD_PHY_Init() ? SWD_STATUS_OK : SWD_STATUS_PARAM;
}


SWD_Status_t SWD_Connect(void)
{
    uint8_t count = 0U;
    const SWD_Sequence_t *sequence = SWD_Protocol_GetConnectSequence(&count);

    for (uint8_t i = 0U; i < count; i++)
    {
        SWD_PHY_WriteBits(sequence[i].value, sequence[i].bits);
    }

    return SWD_STATUS_OK;
}


SWD_Status_t SWD_Transfer(bool ap, bool read, uint8_t addr, uint32_t *data)
{
    SWD_Status_t status;
    uint8_t retries = SWD_WAIT_RETRIES;

    if (data == NULL)
    {
        return SWD_STATUS_PARAM;
    }

    for (;;)
    {
        status = SWD_TransferOnce(ap, read, addr, data);

        if (status != SWD_STATUS_WAIT)
        {
            break;
        }

        if (retries == 0U)
        {
            return SWD_STATUS_WAIT;
        }

        retries--;
    }

    if (status == SWD_STATUS_FAULT)
    {
        /* Clear the sticky error flags, otherwise every transfer keeps faulting. */
        uint32_t abort_value = SWD_PROTOCOL_ABORT_CLEAR_STICKY;

        (void)SWD_TransferOnce(false, false, SWD_PROTOCOL_DP_ABORT_ADDR, &abort_value);
    }

    return status;
}



SWD_Status_t SWD_ReadDPRegister(uint8_t address, uint32_t *data)
{
    if (data == NULL)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    *data = 0U;

    return SWD_Transfer(false, true, address, data);
}


SWD_Status_t SWD_WriteDPRegister(uint8_t address, uint32_t data)
{
    return SWD_Transfer(false, false, address, &data);
}


SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode)
{
    return SWD_ReadDPRegister(0x00U, idcode);
}



/* --------------------------------------------------------------------------
 * Request Debug and System Power
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_RequestDebugSystemPower(void)
{
    SWD_Status_t status;
    uint32_t ctrl_stat = 0U;

    /* Request Debug and System power-up. */
    status = SWD_WriteDPRegister(
        SWD_DP_REG_CTRL_STAT,
        SWD_CTRL_STAT_POWER_REQ_MASK
    );

    if (status != SWD_STATUS_OK)
    {
        return status;
    }

    /* Wait for power-up acknowledgements. */
    for (uint32_t i = 0U; i < SWD_POWERUP_TIMEOUT_POLLS; i++)
    {
        status = SWD_ReadDPRegister(
            SWD_DP_REG_CTRL_STAT,
            &ctrl_stat
        );

        if (status != SWD_STATUS_OK)
        {
            return status;
        }

        if ((ctrl_stat & SWD_CTRL_STAT_POWER_ACK_MASK) ==
            SWD_CTRL_STAT_POWER_ACK_MASK)
        {
            return SWD_STATUS_OK;
        }
    }

    return SWD_STATUS_TIMEOUT;
}



SWD_Status_t SWD_TargetHardwareReset(void)
{


    return SWD_STATUS_OK;
}


SWD_Status_t SWD_RequestSystemReset(void)
{
    uint32_t reset_value;

    reset_value = SWD_SCB_AIRCR_VECTKEY |
                  SWD_SCB_AIRCR_SYSRESETREQ;

    return SWD_Mem_Write32(SWD_SCB_AIRCR_ADDR,
                           reset_value);
}



SWD_Status_t SWD_LineReset(void)
{
    SWD_Status_t status;

    // SWD_SetDataOutput();

    // SWD_WriteClockCycles(1U, 56U);

    // SWD_WriteBits(0xE79EU, 16U);

    // SWD_WriteClockCycles(1U, 56U);

    // SWD_SetDataInput();

    status = SWD_ReadDPIDCODE(NULL); /* Adapt to your API */

    return status;
}