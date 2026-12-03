#ifndef STM32F4_FLASH_H
#define STM32F4_FLASH_H

#include <stdint.h>
#include "../../../swd/swd_types.h"

/*
 * STM32F401xC Flash controller over SWD MEM-AP.
 * Programming uses 32-bit parallelism and therefore assumes target VDD
 * is within 2.7 V to 3.6 V. Erase supports mass erase and address-range sector erase.
 */
SWD_Status_t STM32F4_Flash_Unlock(void);
SWD_Status_t STM32F4_Flash_Lock(void);
SWD_Status_t STM32F4_Flash_MassErase(void);
SWD_Status_t STM32F4_Flash_EraseRange(uint32_t address, uint32_t size);
SWD_Status_t STM32F4_Flash_Program(uint32_t address,
                                   const uint32_t *data,
                                   uint32_t words);
SWD_Status_t STM32F4_Flash_Verify(uint32_t address,
                                  const uint32_t *data,
                                  uint32_t words,
                                  uint32_t *mismatches);

#endif /* STM32F4_FLASH_H */
