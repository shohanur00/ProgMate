#include <stddef.h>
#include <stdint.h>

#include "storage.h"

Storage_Status_t Storage_ReadExact(
    const Storage_t *storage,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length)
{
    uint32_t bytes_read = 0U;
    Storage_Status_t status;

    if (length == 0U)
    {
        return STORAGE_STATUS_OK;
    }

    if ((storage == NULL) || (buffer == NULL) ||
        (storage->context == NULL) || (storage->read == NULL))
    {
        return STORAGE_STATUS_INVALID_ARGUMENT;
    }

    /* Subtraction-based bounds check avoids offset + length overflow. */
    if ((offset > storage->capacity_bytes) ||
        (length > (storage->capacity_bytes - offset)))
    {
        return STORAGE_STATUS_OUT_OF_RANGE;
    }

    status = storage->read(storage->context, offset, buffer, length,
                           &bytes_read);
    if (status != STORAGE_STATUS_OK)
    {
        return status;
    }

    if (bytes_read != length)
    {
        return STORAGE_STATUS_SHORT_READ;
    }

    return STORAGE_STATUS_OK;
}
