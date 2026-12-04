#include "systemclock.h"
#include "stm32g431xx.h"


#define SYSTEMCLOCK_FREQ_HZ    170000000UL


void SystemClock_Init(void)
{
    /*
     * STM32G431 must use Range 1 boost mode above 150 MHz.
     * R1MODE=0 selects boost mode; enable the PWR interface clock before
     * touching PWR_CR5. Do this while still on the reset clock (HSI16).
     */
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    (void)RCC->APB1ENR1;
    PWR->CR5 &= ~PWR_CR5_R1MODE;

    // Enable external 8 MHz active oscillator (HSE bypass mode).
    RCC->CR |= RCC_CR_HSEBYP | RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)); // Wait until HSE is ready

    // Configure Flash for 170 MHz before increasing the system clock.
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | (4U << FLASH_ACR_LATENCY_Pos);

    // Configure PLL: 8 MHz / 1 * 85 / 4 = 170 MHz.
   RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_HSE |
               (1U  << RCC_PLLCFGR_PLLM_Pos) |
               (85U << RCC_PLLCFGR_PLLN_Pos) |
               (0U  << RCC_PLLCFGR_PLLR_Pos) |
               RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)); // Wait until PLL is ready

    // Select PLL as system clock source.
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL); // Wait until PLL is used as system clock

    // Update SystemCoreClock variable
    // SystemCoreClockUpdate();
    
}

/*
 * Prepare the independent 48 MHz clock required by the STM32G431 USB FS
 * peripheral. HSI48 is synchronized from USB SOF packets by CRS, allowing
 * the existing 170 MHz SYSCLK PLL configuration to remain unchanged.
 *
 * Returns 1 when HSI48 is ready and CRS is configured, otherwise 0.
 */
uint8_t SystemClock_USB48_Init(void)
{
    uint32_t timeout = 1000000UL;

    RCC->CRRCR |= RCC_CRRCR_HSI48ON;
    while ((RCC->CRRCR & RCC_CRRCR_HSI48RDY) == 0U)
    {
        if (timeout-- == 0U)
        {
            return 0U;
        }
    }

    /* CLK48SEL = 00 selects HSI48 for USB FS. */
    RCC->CCIPR &= ~RCC_CCIPR_CLK48SEL;

    /* Enable and reset CRS before configuring USB SOF synchronization. */
    RCC->APB1ENR1 |= RCC_APB1ENR1_CRSEN;
    (void)RCC->APB1ENR1;
    RCC->APB1RSTR1 |= RCC_APB1RSTR1_CRSRST;
    RCC->APB1RSTR1 &= ~RCC_APB1RSTR1_CRSRST;

    CRS->ICR = CRS_ICR_SYNCOKC | CRS_ICR_SYNCWARNC |
               CRS_ICR_ERRC | CRS_ICR_ESYNCC;

    /*
     * 48 MHz target / 1 kHz USB SOF:
     * RELOAD = 48000 - 1 (0xBB7F), FELIM = 0x22,
     * SYNCSRC = USB SOF, divider = 1, rising edge.
     */
    CRS->CFGR = 0x0000BB7FUL |
                (0x22UL << CRS_CFGR_FELIM_Pos) |
                CRS_CFGR_SYNCSRC_1;

    /* Preserve the factory trim value and enable automatic correction. */
    CRS->CR |= CRS_CR_AUTOTRIMEN | CRS_CR_CEN;

    return 1U;
}

uint32_t SystemClock_GetFrequency(void)
{
    return SYSTEMCLOCK_FREQ_HZ;
}