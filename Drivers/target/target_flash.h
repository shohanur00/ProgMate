#ifndef TARGET_FLASH_H
#define TARGET_FLASH_H
#include <stdint.h>
#include "../swd/swd_types.h"

typedef struct
{
    uint32_t dp_idcode;
    uint32_t cpuid;
    uint32_t dbg_idcode;
    /* Vendor-normalized identity fields; interpretation belongs to the driver. */
    uint32_t device_id;
    uint32_t revision_id;
    uint32_t flash_size_bytes;
    uint32_t sram_start_address;
    uint32_t sram_size_bytes;
} Target_RuntimeInfo_t;

typedef enum
{
    TARGET_FLASH_ERASE_MASS = 0,
    TARGET_FLASH_ERASE_RANGE
} Target_FlashEraseMode_t;

typedef struct
{
    SWD_Status_t (*read_identity)(void *context, Target_RuntimeInfo_t *info);
    SWD_Status_t (*unlock)(void *context);
    SWD_Status_t (*lock)(void *context);
    SWD_Status_t (*erase)(void *context, Target_FlashEraseMode_t mode,
                          uint32_t address, uint32_t size);
    SWD_Status_t (*program)(void *context, uint32_t address,
                            const uint32_t *data, uint32_t words);
    SWD_Status_t (*verify)(void *context, uint32_t address,
                           const uint32_t *data, uint32_t words,
                           uint32_t *mismatches);
} Target_FlashOps_t;

typedef struct
{
    uint16_t vendor_id;
    uint16_t family_id;
    uint16_t algorithm_id;
    uint16_t program_unit_bytes;
    uint32_t flash_start;
    uint32_t flash_size;
    uint32_t sram_start;
    uint32_t sram_size;
    uint32_t erase_unit_bytes;
    uint32_t capabilities;
    const Target_FlashOps_t *ops;
    void *context;
} Target_Flash_t;

#endif /* TARGET_FLASH_H */
