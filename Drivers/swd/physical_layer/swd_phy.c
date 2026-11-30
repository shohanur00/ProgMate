
/**
 * @file    swd_phy.c
 * @brief   Optimized SWD physical layer for STM32G431.
 */

#include "swd_phy.h"
#include "board.h"
#include "cdefs/cdefs.h"

/* --------------------------------------------------------------------------
 * Configuration
 * -------------------------------------------------------------------------- */

#define SWD_PHY_LINE_RESET_CYCLES    56U

#ifndef SWD_PHY_HALF_PERIOD_LOOPS
#define SWD_PHY_HALF_PERIOD_LOOPS    2U
#endif

#define SWD_SWCLK_MASK               (1UL << SWD_SWCLK_PIN)
#define SWD_SWDIO_MASK               (1UL << SWD_SWDIO_PIN)

#define SWD_SWDIO_MODE_SHIFT         (SWD_SWDIO_PIN * 2U)
#define SWD_SWDIO_MODE_MASK          (3UL << SWD_SWDIO_MODE_SHIFT)
#define SWD_SWDIO_OUTPUT_MODE       (1UL << SWD_SWDIO_MODE_SHIFT)

/* --------------------------------------------------------------------------
 * Private helpers
 * -------------------------------------------------------------------------- */

static inline void SWD_PHY_Delay(void)
{
    for (volatile uint32_t i = 0U;
         i < SWD_PHY_HALF_PERIOD_LOOPS;
         i++)
    {
        __asm volatile ("nop");
    }
}


/* Direct GPIO register access: no generic GPIO driver overhead. */

static inline void SWD_PHY_WriteSWCLK(bool state)
{
    if (state)
    {
        SWD_SWCLK_PORT->BSRR = SWD_SWCLK_MASK;
    }
    else
    {
        SWD_SWCLK_PORT->BSRR = SWD_SWCLK_MASK << 16U;
    }
}


static inline void SWD_PHY_WriteSWDIO(bool state)
{
    if (state)
    {
        SWD_SWDIO_PORT->BSRR = SWD_SWDIO_MASK;
    }
    else
    {
        SWD_SWDIO_PORT->BSRR = SWD_SWDIO_MASK << 16U;
    }
}


static inline bool SWD_PHY_ReadSWDIO(void)
{
    return ((SWD_SWDIO_PORT->IDR & SWD_SWDIO_MASK) != 0U);
}


/*
 * Load output level before enabling the output driver.
 */
static inline void SWD_PHY_SetSWDIOOutput(bool level)
{
    SWD_PHY_WriteSWDIO(level);

    SWD_SWDIO_PORT->MODER =
        (SWD_SWDIO_PORT->MODER & ~SWD_SWDIO_MODE_MASK) |
        SWD_SWDIO_OUTPUT_MODE;
}


static inline void SWD_PHY_SetSWDIOInput(void)
{
    SWD_SWDIO_PORT->MODER &= ~SWD_SWDIO_MODE_MASK;
}


/* --------------------------------------------------------------------------
 * Bit operations
 * -------------------------------------------------------------------------- */

/*
 * Host -> target.
 *
 * SWCLK is already LOW when this function starts.
 * Therefore, an additional LOW write is unnecessary.
 */
static inline void SWD_PHY_WriteBit(bool bit)
{
    SWD_PHY_WriteSWDIO(bit);
    SWD_PHY_Delay();

    SWD_PHY_WriteSWCLK(true);
    SWD_PHY_Delay();

    SWD_PHY_WriteSWCLK(false);
}


/*
 * Target -> host.
 *
 * Sample SWDIO during the LOW phase, before rising edge.
 */
static inline bool SWD_PHY_ReadBit(void)
{
    bool bit;

    SWD_PHY_Delay();

    bit = SWD_PHY_ReadSWDIO();

    SWD_PHY_WriteSWCLK(true);
    SWD_PHY_Delay();

    SWD_PHY_WriteSWCLK(false);

    return bit;
}


/*
 * One full clock cycle.
 * SWCLK is already LOW when this function starts.
 */
static inline void SWD_PHY_ClockPulse(void)
{
    SWD_PHY_Delay();

    SWD_PHY_WriteSWCLK(true);
    SWD_PHY_Delay();

    SWD_PHY_WriteSWCLK(false);
}


/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

bool SWD_PHY_Init(void)
{
    SWD_PHY_WriteSWCLK(false);
    SWD_PHY_SetSWDIOOutput(true);

    return true;
}


void SWD_PHY_TurnaroundToTarget(void)
{
    SWD_PHY_SetSWDIOInput();
    SWD_PHY_ClockPulse();
}


void SWD_PHY_TurnaroundToHost(void)
{
    SWD_PHY_ClockPulse();
    SWD_PHY_SetSWDIOOutput(false);
}


void SWD_PHY_WriteBits(uint32_t value, uint8_t count)
{
    for (uint8_t i = 0U; i < count; i++)
    {
        SWD_PHY_WriteBit(((value >> i) & 1U) != 0U);
    }
}


uint32_t SWD_PHY_ReadBits(uint8_t count)
{
    uint32_t value = 0U;

    for (uint8_t i = 0U; i < count; i++)
    {
        value |= ((uint32_t)SWD_PHY_ReadBit() << i);
    }

    return value;
}


void SWD_PHY_LineReset(void)
{
    SWD_PHY_SetSWDIOOutput(true);

    for (uint32_t i = 0U;
         i < SWD_PHY_LINE_RESET_CYCLES;
         i++)
    {
        SWD_PHY_ClockPulse();
    }
}
