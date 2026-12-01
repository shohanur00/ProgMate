/**
 * @file    swd_mem.c
 * @brief   MEM-AP memory access over SWD. API and rules: see swd_mem.h.
 *
 * AP accesses are posted by the debug port:
 *   - A DRW read returns the data of the previous read, so the first read of a
 *     sequence is stale and the last word is fetched from DP RDBUFF.
 *   - A DRW write is only confirmed by the next DP access, so every write
 *     sequence ends with a RDBUFF read to flush it and collect its status.
 */

#include <stdint.h>
#include <stddef.h>

#include "swd_mem.h"
#include "../swd.h"


/* --------------------------------------------------------------------------
 * Register addresses
 * -------------------------------------------------------------------------- */

/* DP registers */
#define DP_REG_SELECT           0x08U
#define DP_REG_RDBUFF           0x0CU

/* MEM-AP registers (bank 0) */
#define AP_REG_CSW              0x00U
#define AP_REG_TAR              0x04U
#define AP_REG_DRW              0x0CU


/* --------------------------------------------------------------------------
 * CSW configuration
 * -------------------------------------------------------------------------- */

/* 32-bit access size. Prot bits as commonly used for Cortex-M. */
#define MEMAP_CSW_32BIT         0x23000002UL

/* AddrInc = single (bits [5:4] = 01): TAR increments after each DRW access. */
#define MEMAP_CSW_32BIT_INC     (MEMAP_CSW_32BIT | (1UL << 4U))

/* ADIv5 guarantees TAR auto-increment only inside a 1 KB block (at least 10 bits). */
#define MEMAP_AUTOINC_BLOCK     0x400UL


/* --------------------------------------------------------------------------
 * Private helpers
 * -------------------------------------------------------------------------- */

/* Number of words from 'address' up to the next 1 KB boundary (1..256). */
static uint32_t Mem_WordsToBoundary(uint32_t address)
{
    return (MEMAP_AUTOINC_BLOCK - (address & (MEMAP_AUTOINC_BLOCK - 1UL))) / 4UL;
}


/* Read one block that does not cross a 1 KB boundary. words >= 1. */
static SWD_Status_t Mem_ReadChunk(uint32_t address, uint32_t *buffer, uint32_t words)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t stale = 0U;

    status = SWD_Transfer(true, false, AP_REG_TAR, &tar);
    if (status != SWD_STATUS_OK) { return status; }

    /* The first DRW read is posted: its answer is stale and dropped. */
    status = SWD_Transfer(true, true, AP_REG_DRW, &stale);
    if (status != SWD_STATUS_OK) { return status; }

    /* Each further DRW read returns the word requested by the previous one. */
    for (uint32_t i = 1U; i < words; i++)
    {
        status = SWD_Transfer(true, true, AP_REG_DRW, &buffer[i - 1U]);
        if (status != SWD_STATUS_OK) { return status; }
    }

    /* RDBUFF returns the last word without starting a new read. */
    return SWD_ReadDPRegister(DP_REG_RDBUFF, &buffer[words - 1U]);
}


/* Write one block that does not cross a 1 KB boundary. words >= 1. */
static SWD_Status_t Mem_WriteChunk(uint32_t address, const uint32_t *buffer, uint32_t words)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t dummy = 0U;

    if ((address & 3UL) != 0U)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    status = SWD_Transfer(true, false, AP_REG_TAR, &tar);
    if (status != SWD_STATUS_OK) { return status; }

    /* Consecutive words through DRW, TAR auto-increments. */
    for (uint32_t i = 0U; i < words; i++)
    {
        uint32_t data = buffer[i];

        status = SWD_Transfer(true, false, AP_REG_DRW, &data);
        if (status != SWD_STATUS_OK) { return status; }
    }

    /* RDBUFF flushes the final pending write and reports its status. */
    return SWD_ReadDPRegister(DP_REG_RDBUFF, &dummy);
}


/* --------------------------------------------------------------------------
 * Initialisation
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Mem_Init(void)
{
    SWD_Status_t status;
    uint32_t csw = MEMAP_CSW_32BIT_INC;

    status = SWD_WriteDPRegister(DP_REG_SELECT, 0x00000000UL);     /* AP 0, bank 0 */
    if (status != SWD_STATUS_OK) { return status; }

    return SWD_Transfer(true, false, AP_REG_CSW, &csw);
}


/* --------------------------------------------------------------------------
 * Single word
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Mem_Read32(uint32_t address, uint32_t *value)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t dummy = 0U;

    if ((value == NULL) || ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    status = SWD_Transfer(true, false, AP_REG_TAR, &tar);
    if (status != SWD_STATUS_OK) { return status; }

    /* DRW read is posted: returns stale data. */
    status = SWD_Transfer(true, true, AP_REG_DRW, &dummy);
    if (status != SWD_STATUS_OK) { return status; }

    /* RDBUFF returns the real value. */
    return SWD_ReadDPRegister(DP_REG_RDBUFF, value);
}


SWD_Status_t SWD_Mem_Write32(uint32_t address, uint32_t value)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t data  = value;
    uint32_t dummy = 0U;

    if ((address & 3UL) != 0U)
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    status = SWD_Transfer(true, false, AP_REG_TAR, &tar);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Transfer(true, false, AP_REG_DRW, &data);
    if (status != SWD_STATUS_OK) { return status; }

    /* Writes are posted too: reading RDBUFF waits for the write and reports its status. */
    return SWD_ReadDPRegister(DP_REG_RDBUFF, &dummy);
}


/* --------------------------------------------------------------------------
 * Blocks
 * -------------------------------------------------------------------------- */

SWD_Status_t SWD_Mem_ReadBlock(uint32_t address,
                               uint32_t *buffer,
                               uint32_t words)
{
    SWD_Status_t status;

    if (words == 0U)
    {
        return SWD_STATUS_OK;
    }

    if ((buffer == NULL) || ((address & 3UL) != 0U) ||
        ((words - 1U) > ((UINT32_MAX - address) / 4UL)))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    while (words > 0U)
    {
        uint32_t to_boundary = Mem_WordsToBoundary(address);
        uint32_t chunk       = (words < to_boundary) ? words : to_boundary;

        status = Mem_ReadChunk(address, buffer, chunk);
        if (status != SWD_STATUS_OK) { return status; }

        address += chunk * 4UL;
        buffer  += chunk;
        words   -= chunk;
    }

    return SWD_STATUS_OK;        /* also for words == 0: nothing to do */
}


SWD_Status_t SWD_Mem_WriteBlock(uint32_t address,
                                const uint32_t *buffer,
                                uint32_t words)
{
    SWD_Status_t status;

    if (words == 0U)
    {
        return SWD_STATUS_OK;
    }

    if ((buffer == NULL) || ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    /* The last word must still lie below the end of the 32-bit address space. */
    if ((words - 1U) > ((UINT32_MAX - address) / 4UL))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    while (words > 0U)
    {
        uint32_t to_boundary = Mem_WordsToBoundary(address);
        uint32_t chunk       = (words < to_boundary) ? words : to_boundary;

        status = Mem_WriteChunk(address, buffer, chunk);
        if (status != SWD_STATUS_OK) { return status; }

        address += chunk * 4UL;
        buffer  += chunk;
        words   -= chunk;
    }

    return SWD_STATUS_OK;
}