#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "crc.h"

static void Test_KnownVector(void)
{
    static const uint8_t input[] = "123456789";
    CRC32_IEEE_Context_t context;

    assert(CRC32_IEEE(input, 9U) == 0xCBF43926UL);

    CRC32_IEEE_Init(&context);
    CRC32_IEEE_Update(&context, input, 9U);
    assert(CRC32_IEEE_Final(&context) == 0xCBF43926UL);
}

static void Test_ChunkBoundaries(void)
{
    static const uint8_t input[] =
        "ProgMate streaming CRC test with uneven chunk boundaries.";
    const uint32_t length = (uint32_t)(sizeof(input) - 1U);
    const uint32_t chunk_sizes[] = {1U, 2U, 3U, 5U, 7U, 16U, 31U};
    uint32_t chunk_index;

    for (chunk_index = 0U;
         chunk_index < (uint32_t)(sizeof(chunk_sizes) / sizeof(chunk_sizes[0]));
         chunk_index++)
    {
        CRC32_IEEE_Context_t context;
        uint32_t offset = 0U;
        const uint32_t chunk_size = chunk_sizes[chunk_index];

        CRC32_IEEE_Init(&context);
        while (offset < length)
        {
            uint32_t count = length - offset;
            if (count > chunk_size)
            {
                count = chunk_size;
            }

            CRC32_IEEE_Update(&context, &input[offset], count);
            offset += count;
        }

        assert(CRC32_IEEE_Final(&context) == CRC32_IEEE(input, length));
    }
}

static void Test_ZeroLengthAndNullHandling(void)
{
    static const uint8_t input[] = {0x12U, 0x34U, 0x56U};
    CRC32_IEEE_Context_t context;
    uint32_t expected = CRC32_IEEE(input, sizeof(input));

    CRC32_IEEE_Init(&context);
    CRC32_IEEE_Update(&context, NULL, 0U);
    CRC32_IEEE_Update(&context, input, 0U);
    assert(CRC32_IEEE_Final(&context) == 0U);

    CRC32_IEEE_Update(&context, input, 1U);
    CRC32_IEEE_Update(&context, NULL, 2U);
    CRC32_IEEE_Update(&context, &input[1], 2U);
    assert(CRC32_IEEE_Final(&context) == expected);

    assert(CRC32_IEEE(NULL, 0U) == 0U);
    assert(CRC32_IEEE(NULL, 3U) == 0U);
    assert(CRC32_IEEE(input, 0U) == 0U);

    CRC32_IEEE_Init(NULL);
    CRC32_IEEE_Update(NULL, input, sizeof(input));
    assert(CRC32_IEEE_Final(NULL) == 0U);
}

int main(void)
{
    Test_KnownVector();
    Test_ChunkBoundaries();
    Test_ZeroLengthAndNullHandling();

    puts("crc32 incremental host tests: PASS");
    return 0;
}
