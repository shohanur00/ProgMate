#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>

/**
 * @file storage.h
 * @brief Read-only byte-addressable storage interface.
 *
 * A successful backend read must report exactly the requested number of
 * bytes. Storage_ReadExact() enforces this contract for all backends.
 */

typedef enum
{
    STORAGE_STATUS_OK = 0,
    STORAGE_STATUS_INVALID_ARGUMENT,
    STORAGE_STATUS_OUT_OF_RANGE,
    STORAGE_STATUS_IO_ERROR,
    STORAGE_STATUS_SHORT_READ,
    STORAGE_STATUS_NOT_READY
} Storage_Status_t;

/**
 * @brief Read bytes from a storage backend.
 *
 * @param context    Backend-owned context.
 * @param offset     Byte offset relative to the storage device.
 * @param buffer     Destination buffer.
 * @param length     Requested byte count.
 * @param bytes_read Actual byte count reported by the backend.
 *
 * A backend must set *bytes_read to the number of bytes actually transferred.
 * Returning STORAGE_STATUS_OK with fewer bytes than requested is treated as
 * STORAGE_STATUS_SHORT_READ by Storage_ReadExact().
 */
typedef Storage_Status_t (*Storage_ReadFn)(
    void *context,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length,
    uint32_t *bytes_read
);

typedef struct
{
    void *context;
    uint32_t capacity_bytes;
    Storage_ReadFn read;
} Storage_t;

/**
 * @brief Read exactly length bytes after checking storage bounds.
 *
 * A zero-length read succeeds without invoking the backend. For non-zero
 * reads, storage, buffer, context and read callback must be valid.
 */
Storage_Status_t Storage_ReadExact(
    const Storage_t *storage,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length
);

#endif /* STORAGE_H */
