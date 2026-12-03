#ifndef STORAGE_RAM_H
#define STORAGE_RAM_H

#include <stdint.h>
#include "../storage.h"

/**
 * @file storage_ram.h
 * @brief Read-only adapter for an existing memory-resident image.
 */

typedef struct
{
    const uint8_t *data;
} Storage_RamContext_t;

/**
 * @brief Initialize a Storage_t backed by an existing RAM/Flash byte array.
 *
 * The adapter does not copy or own the supplied data. The data and context
 * must remain valid for the lifetime of the Storage_t instance.
 */
Storage_Status_t Storage_Ram_Init(
    Storage_t *storage,
    Storage_RamContext_t *context,
    const void *data,
    uint32_t capacity_bytes
);

#endif /* STORAGE_RAM_H */
