#ifndef STM32G0_TARGET_H
#define STM32G0_TARGET_H
#include "../../target_flash.h"
#include "../../package/target_package_format.h"

#define STM32G0_FLASH_START        0x08000000UL
#define STM32G0_SRAM_START         0x20000000UL
#define STM32G0_FLASH_ERASE_UNIT   2048UL
#define STM32G0_FLASH_PROGRAM_UNIT 8U

/*
 * Documented single-bank STM32G030 geometry.
 * DS12991 Rev 6, Table 1, Section 3.4 and Section 7.
 * RM0454 Rev 5, Table 6 and Section 3.2.
 */
#define STM32G0_G030_X6_FLASH_BYTES (32UL * 1024UL)
#define STM32G0_G030_X8_FLASH_BYTES (64UL * 1024UL)
#define STM32G0_G030_SRAM_BYTES     (8UL * 1024UL)
#define STM32G0_G030_PAGE_BYTES     2048UL

#define STM32G0_MAX2(a, b) (((a) > (b)) ? (a) : (b))

/*
 * Geometry list is the source for the runtime table and compile-time checks.
 * Keep the row values documented next to their device definitions in
 * stm32g0_target.c.
 */
#define STM32G0_DEVICE_GEOMETRY_LIST(X) \
    X(G030_X6, 0x0466UL, STM32G0_G030_SRAM_BYTES, STM32G0_G030_X6_FLASH_BYTES, STM32G0_G030_PAGE_BYTES) \
    X(G030_X8, 0x0466UL, STM32G0_G030_SRAM_BYTES, STM32G0_G030_X8_FLASH_BYTES, STM32G0_G030_PAGE_BYTES)

/*
 * C11 file-scope initializers require integer constant expressions. The
 * maxima are expressions over the named geometry constants; compile-time
 * assertions in stm32g0_target.c ensure no table row can exceed them.
 */
#define STM32G0_FLASH_MAX_SIZE_BYTES \
    STM32G0_MAX2(STM32G0_G030_X6_FLASH_BYTES, STM32G0_G030_X8_FLASH_BYTES)
#define STM32G0_FLASH_SIZE_BYTES STM32G0_FLASH_MAX_SIZE_BYTES
#define STM32G0_SRAM_SIZE_BYTES STM32G0_G030_SRAM_BYTES

extern const Target_Flash_t STM32G0_FlashTarget;
#endif /* STM32G0_TARGET_H */
