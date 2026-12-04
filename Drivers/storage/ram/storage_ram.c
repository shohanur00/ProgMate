#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "storage_ram.h"

static Storage_Status_t Storage_Ram_Read(
    void *context,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length,
    uint32_t *bytes_read)
{
    const Storage_RamContext_t *ram = (const Storage_RamContext_t *)context;

    if ((ram == NULL) || (buffer == NULL) || (bytes_read == NULL) ||
        (ram->data == NULL))
    {
        return STORAGE_STATUS_INVALID_ARGUMENT;
    }

    *bytes_read = 0U;
    (void)memcpy(buffer, &ram->data[offset], length);
    *bytes_read = length;

    return STORAGE_STATUS_OK;
}

Storage_Status_t Storage_Ram_Init(
    Storage_t *storage,
    Storage_RamContext_t *context,
    const void *data,
    uint32_t capacity_bytes)
{
    if ((storage == NULL) || (context == NULL) ||
        ((data == NULL) && (capacity_bytes != 0U)))
    {
        return STORAGE_STATUS_INVALID_ARGUMENT;
    }

    context->data = (const uint8_t *)data;

    storage->context = context;
    storage->capacity_bytes = capacity_bytes;
    storage->read = Storage_Ram_Read;

    return STORAGE_STATUS_OK;
}
