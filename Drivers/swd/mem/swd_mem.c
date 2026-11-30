#include <stdint.h>
#include <stddef.h>

#include "swd_mem.h"
#include "../swd.h"


#define DP_REG_SELECT    0x08U
#define DP_REG_RDBUFF    0x0CU

#define AP_REG_CSW       0x00U
#define AP_REG_TAR       0x04U
#define AP_REG_DRW       0x0CU

#define MEMAP_CSW_32BIT     0x23000002UL
#define MEMAP_CSW_32BIT_INC (MEMAP_CSW_32BIT | (1UL << 4U))

#define MEMAP_AUTOINC_BLOCK 0x400UL

/* 32-bit access, no auto-increment. Prot bits as commonly used for Cortex-M. */
#define MEMAP_CSW_32BIT  0x23000002UL


SWD_Status_t SWD_Mem_Init(void)
{
    SWD_Status_t status;
    uint32_t csw = MEMAP_CSW_32BIT_INC;

    status = SWD_WriteDPRegister(DP_REG_SELECT, 0x00000000UL);
    if (status != SWD_STATUS_OK)
    {
        return status;
    }

    return SWD_Transfer(true, false, AP_REG_CSW, &csw);
}


SWD_Status_t SWD_Mem_Read32(uint32_t address, uint32_t *value)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t dummy = 0U;

    if (value == NULL)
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


/* CSW with AddrInc = single (bits [5:4] = 01): TAR increments after each DRW access. */
#define MEMAP_CSW_32BIT_INC   (MEMAP_CSW_32BIT | (1UL << 4U))

/* ADIv5 guarantees TAR auto-increment only inside a 1 KB block (at least 10 bits). */
#define MEMAP_AUTOINC_BLOCK   0x400UL


/* One block that does not cross a 1 KB boundary. words >= 1. */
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


SWD_Status_t SWD_Mem_ReadBlock(uint32_t address,
                               uint32_t *buffer,
                               uint32_t words)
{
    SWD_Status_t status;

    if ((buffer == NULL) || ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    if (words == 0U)
    {
        return SWD_STATUS_OK;
    }

    while (words > 0U)
    {
        uint32_t to_boundary =
            (MEMAP_AUTOINC_BLOCK -
            (address & (MEMAP_AUTOINC_BLOCK - 1UL))) / 4UL;

        uint32_t chunk = (words < to_boundary) ? words : to_boundary;

        status = Mem_ReadChunk(address, buffer, chunk);

        if (status != SWD_STATUS_OK)
        {
            return status;
        }

        address += chunk * 4UL;
        buffer  += chunk;
        words   -= chunk;
    }

    return SWD_STATUS_OK;
}


SWD_Status_t SWD_Mem_Write32(uint32_t address, uint32_t value)
{
    SWD_Status_t status;
    uint32_t tar   = address;
    uint32_t data  = value;
    uint32_t dummy = 0U;

    status = SWD_Transfer(true, false, AP_REG_TAR, &tar);
    if (status != SWD_STATUS_OK) { return status; }

    status = SWD_Transfer(true, false, AP_REG_DRW, &data);
    if (status != SWD_STATUS_OK) { return status; }

    /* Writes are posted too: reading RDBUFF waits for the write and reports its status. */
    return SWD_ReadDPRegister(DP_REG_RDBUFF, &dummy);
}


SWD_Status_t SWD_Mem_WriteBlock(uint32_t address,
                                const uint32_t *buffer,
                                uint32_t words)
{
    SWD_Status_t status;
    uint32_t dummy = 0U;

    if ((buffer == NULL) || ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    if (words == 0U)
    {
        return SWD_STATUS_OK;
    }

    /* Prevent address overflow while processing the requested range. */
    if ((words - 1U) > ((UINT32_MAX - address) / 4UL))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    while (words > 0U)
    {
        uint32_t tar = address;

        uint32_t to_boundary =
            (MEMAP_AUTOINC_BLOCK -
            (address & (MEMAP_AUTOINC_BLOCK - 1UL))) / 4UL;

        uint32_t chunk = (words < to_boundary) ? words : to_boundary;

        /* Set the starting target address for this chunk. */
        status = SWD_Transfer(true, false, AP_REG_TAR, &tar);

        if (status != SWD_STATUS_OK)
        {
            return status;
        }

        /* Write consecutive words through DRW. */
        for (uint32_t i = 0U; i < chunk; i++)
        {
            uint32_t data = buffer[i];

            status = SWD_Transfer(true, false, AP_REG_DRW, &data);

            if (status != SWD_STATUS_OK)
            {
                return status;
            }
        }

        /*
         * AP writes are posted.
         * RDBUFF flushes the final pending write and reports its status.
         */
        status = SWD_ReadDPRegister(DP_REG_RDBUFF, &dummy);

        if (status != SWD_STATUS_OK)
        {
            return status;
        }

        address += chunk * 4UL;
        buffer  += chunk;
        words   -= chunk;
    }

    return SWD_STATUS_OK;
}