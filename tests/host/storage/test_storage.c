#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../Drivers/storage/storage.h"
#include "../../../Drivers/storage/ram/storage_ram.h"

typedef struct
{
    const uint8_t *data;
    uint32_t actual_length;
    Storage_Status_t result;
} MockStorage_t;

static Storage_Status_t Mock_Read(
    void *context,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length,
    uint32_t *bytes_read)
{
    MockStorage_t *mock = (MockStorage_t *)context;
    uint32_t count = mock->actual_length;

    if (mock->result != STORAGE_STATUS_OK)
    {
        *bytes_read = 0U;
        return mock->result;
    }

    if (count > length)
    {
        count = length;
    }

    (void)memcpy(buffer, &mock->data[offset], count);
    *bytes_read = count;
    return STORAGE_STATUS_OK;
}

static void Test_RamReadStartMiddleEnd(void)
{
    static const uint8_t source[] = {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U};
    uint8_t output[4] = {0U};
    Storage_t storage;
    Storage_RamContext_t context;

    assert(Storage_Ram_Init(&storage, &context, source, sizeof(source)) ==
           STORAGE_STATUS_OK);

    assert(Storage_ReadExact(&storage, 0U, output, 2U) == STORAGE_STATUS_OK);
    assert(output[0] == 0U && output[1] == 1U);

    assert(Storage_ReadExact(&storage, 3U, output, 3U) == STORAGE_STATUS_OK);
    assert(output[0] == 3U && output[1] == 4U && output[2] == 5U);

    assert(Storage_ReadExact(&storage, 6U, output, 2U) == STORAGE_STATUS_OK);
    assert(output[0] == 6U && output[1] == 7U);
}

static void Test_BoundsAndArguments(void)
{
    static const uint8_t source[] = {1U, 2U, 3U, 4U};
    uint8_t output[4];
    Storage_t storage;
    Storage_RamContext_t context;

    assert(Storage_Ram_Init(&storage, &context, source, sizeof(source)) ==
           STORAGE_STATUS_OK);

    assert(Storage_ReadExact(&storage, 5U, output, 1U) ==
           STORAGE_STATUS_OUT_OF_RANGE);
    assert(Storage_ReadExact(&storage, 3U, output, 2U) ==
           STORAGE_STATUS_OUT_OF_RANGE);
    assert(Storage_ReadExact(&storage, UINT32_MAX, output, 2U) ==
           STORAGE_STATUS_OUT_OF_RANGE);
    assert(Storage_ReadExact(&storage, 0U, NULL, 1U) ==
           STORAGE_STATUS_INVALID_ARGUMENT);
    assert(Storage_ReadExact(NULL, 0U, output, 1U) ==
           STORAGE_STATUS_INVALID_ARGUMENT);
    assert(Storage_ReadExact(&storage, 0U, NULL, 0U) ==
           STORAGE_STATUS_OK);
}

static void Test_BackendErrorAndShortRead(void)
{
    static const uint8_t source[] = {10U, 11U, 12U, 13U};
    uint8_t output[4];
    MockStorage_t mock = {source, 2U, STORAGE_STATUS_OK};
    Storage_t storage = {&mock, sizeof(source), Mock_Read};

    assert(Storage_ReadExact(&storage, 0U, output, 4U) ==
           STORAGE_STATUS_SHORT_READ);

    mock.result = STORAGE_STATUS_IO_ERROR;
    assert(Storage_ReadExact(&storage, 0U, output, 4U) ==
           STORAGE_STATUS_IO_ERROR);
}

int main(void)
{
    Test_RamReadStartMiddleEnd();
    Test_BoundsAndArguments();
    Test_BackendErrorAndShortRead();

    puts("storage host tests: PASS");
    return 0;
}
