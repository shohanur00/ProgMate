/**
 * @file    swd_phy.h
 * @brief   SWD physical layer (hardware only).
 *
 * @details This layer knows pins, clock timing, bit order and SWDIO
 *          direction. It knows nothing about requests, ACK values,
 *          parity or registers. Everything protocol related lives in
 *          swd_protocol.
 *
 * Signal conventions:
 *   - SWCLK idles LOW. Every clock cycle starts and ends with SWCLK LOW.
 *   - Host to target: SWDIO is set first, then SWCLK is pulsed high and low.
 *   - Target to host: SWDIO is sampled while SWCLK is still LOW, just before
 *     the rising edge.
 *   - Bits are sent and received LSB first.
 *
 * Timing:
 *   - Pins and registers: SWD_SWCLK_* and SWD_SWDIO_* from board.h
 *     (currently SWCLK = PC13, SWDIO = PC14). GPIO_Init() must configure them
 *     before SWD_PHY_Init().
 *   - Speed is set by SWD_PHY_HALF_PERIOD_LOOPS in swd_phy.c (nop loops per
 *     half clock period). It can be overridden from the build flags. The delay
 *     is a software loop, so the real SWCLK frequency depends on the CPU
 *     clock, the compiler optimisation level and the GPIO speed setting. Measure
 *     the frequency again after changing any of them.
 *   - Interrupts are not blocked. An interrupt only stretches a clock phase,
 *     which SWD tolerates.
 *
 * Not thread safe: the pins are shared state.
 */

#ifndef SWD_PHY_H
#define SWD_PHY_H

#include <stdint.h>
#include <stdbool.h>


/**
 * @brief  Put the bus in its idle state.
 *
 * SWCLK is driven low and SWDIO is driven as an output, high.
 * Assumes GPIO_Init() has already configured the SWD pins.
 *
 * @return true on success
 */
bool SWD_PHY_Init(void);


/**
 * @brief  Drive bits on SWDIO.
 *
 * One SWCLK cycle per bit, LSB first.
 *
 * @param value  bits to send
 * @param count  number of bits, 1..32
 *
 * Precondition: the host owns SWDIO (output mode).
 */
void SWD_PHY_WriteBits(uint32_t value, uint8_t count);


/**
 * @brief  Sample bits from SWDIO.
 *
 * One SWCLK cycle per bit, LSB first.
 *
 * @param count  number of bits, 1..32
 * @return       the bits received, first bit in bit 0
 *
 * Precondition: SWDIO is released (see SWD_PHY_TurnaroundToTarget).
 */
uint32_t SWD_PHY_ReadBits(uint8_t count);


/**
 * @brief  Hand SWDIO to the target.
 *
 * The host releases SWDIO (input), then one SWCLK cycle is issued while
 * nobody drives the line.
 */
void SWD_PHY_TurnaroundToTarget(void);


/**
 * @brief  Take SWDIO back from the target.
 *
 * One SWCLK cycle is issued while SWDIO is still an input, then the host
 * drives SWDIO as an output, low.
 */
void SWD_PHY_TurnaroundToHost(void);


/**
 * @brief  Send a line reset (SWDIO high for SWD_PHY_LINE_RESET_CYCLES clocks).
 *
 * Optional: swd_protocol currently sends its own line reset with
 * SWD_PHY_WriteBits(), so nothing calls this function.
 */
void SWD_PHY_LineReset(void);

#endif /* SWD_PHY_H */