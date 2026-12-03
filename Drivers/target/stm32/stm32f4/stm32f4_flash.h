#ifndef STM32F4_FLASH_H
#define STM32F4_FLASH_H

#include <stdint.h>
#include "../../../swd/swd_types.h"

/*
 * Device-specific Flash geometry is supplied by the selected target.
 * The erase engine consumes this descriptor without assuming sector sizes/count.
 */
typedef struct
{
    uint32_t start_address;
    uint32_t size_bytes;
    uint32_t hardware_id;
} STM32F4_FlashSector_t;

typedef struct
{
    uint32_t flash_start;
    uint32_t flash_size;
    const STM32F4_FlashSector_t *sectors;
    uint32_t sector_count;
} STM32F4_FlashGeometry_t;

/* Programming uses 32-bit parallelism and assumes target VDD is 2.7 V to 3.6 V. */
SWD_Status_t STM32F4_Flash_Unlock(void);
SWD_Status_t STM32F4_Flash_Lock(void);
SWD_Status_t STM32F4_Flash_MassErase(void);
SWD_Status_t STM32F4_Flash_EraseRange(const STM32F4_FlashGeometry_t *geometry,
                                      uint32_t address, uint32_t size);
SWD_Status_t STM32F4_Flash_Program(const STM32F4_FlashGeometry_t *geometry,
                                   uint32_t address,
                                   const uint32_t *data,
                                   uint32_t words);
SWD_Status_t STM32F4_Flash_Verify(const STM32F4_FlashGeometry_t *geometry,
                                  uint32_t address,
                                  const uint32_t *data,
                                  uint32_t words,
                                  uint32_t *mismatches);

#endif /* STM32F4_FLASH_H */
