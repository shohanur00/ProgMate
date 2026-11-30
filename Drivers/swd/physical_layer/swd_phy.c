/**
 * @file    swd_phy.c
 * @brief   SWD physical layer for STM32G431 (bit-banged). API: see swd_phy.h.
 *
 * Optimised for speed: direct GPIO register access (BSRR, IDR, MODER), no
 * generic GPIO driver calls and no timer. The clock speed is set by a nop loop,
 * so it depends on the CPU clock, the compiler optimisation level and the GPIO
 * speed setting.
 *
 * Every clock cycle starts and ends with SWCLK LOW.
 */

#include "swd_phy.h"
#include "board.h"
#include "cdefs/cdefs.h"


/* --------------------------------------------------------------------------
 * Configuration
 * -------------------------------------------------------------------------- */

#define SWD_PHY_LINE_RESET_CYCLES    56U

/*
 * Nop loops per half clock period (SWCLK low phase and high phase each).
 * Larger value = slower SWCLK. Can be overridden from the build flags.
 */
#ifndef SWD_PHY_HALF_PERIOD_LOOPS
#define SWD_PHY_HALF_PERIOD_LOOPS    2U
#endif


/* --------------------------------------------------------------------------
 * Pin masks (derived from board.h)
 * -------------------------------------------------------------------------- */

#define SWD_SWCLK_MASK               (1UL << SWD_SWCLK_PIN)
#define SWD_SWDIO_MASK               (1UL << SWD_SWDIO_PIN)

/* MODER holds two bits per pin: 00 = input, 01 = output. */
#define SWD_SWDIO_MODE_SHIFT         (SWD_SWDIO_PIN * 2U)
#define SWD_SWDIO_MODE_MASK          (3UL << SWD_SWDIO_MODE_SHIFT)
#define SWD_SWDIO_OUTPUT_MODE        (1UL << SWD_SWDIO_MODE_SHIFT)


/* --------------------------------------------------------------------------
 * Private helpers: timing and pins
 * -------------------------------------------------------------------------- */

/* Half clock period. */
static inline void SWD_PHY_Delay(void)
{
    for (uint32_t i = 0U; i < SWD_PHY_HALF_PERIOD_LOOPS; i++)
    {
        __asm volatile ("nop");
    }
}


/* BSRR: lower half sets the pin, upper half (shifted by 16) clears it. */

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


/* Load the output level first, then enable the driver (no glitch on the line). */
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
 * Private helpers: clock and bits
 * -------------------------------------------------------------------------- */

/*
 * Host -> target. SWDIO is set first, then SWCLK pulses high and low.
 * SWCLK is already LOW when this function starts, so no extra LOW write.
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
 * Target -> host. SWDIO is sampled while SWCLK is still LOW, just before the
 * rising edge, then SWCLK pulses high and low.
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


/* One full clock cycle without touching SWDIO. SWCLK is LOW before and after. */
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

    for (uint32_t i = 0U; i < SWD_PHY_LINE_RESET_CYCLES; i++)
    {
        SWD_PHY_ClockPulse();
    }
}