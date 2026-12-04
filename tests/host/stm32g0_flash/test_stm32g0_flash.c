#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../Drivers/target/stm32/stm32g0/stm32g0_flash.h"
#include "../../../Drivers/target/stm32/stm32g0/stm32g0_target.h"
#include "../../../Drivers/swd/mem/swd_mem.h"
#include "../../../Drivers/timecore/timecore.h"

#define TEST_FLASH_BYTES (32UL * 1024UL)
#define TEST_FLASH_WORDS (TEST_FLASH_BYTES / sizeof(uint32_t))
#define TEST_CR_ADDRESS  0x40022014UL
#define TEST_SR_ADDRESS  0x40022010UL

static uint32_t s_flash[TEST_FLASH_WORDS];
static uint32_t s_cr;
static uint32_t s_sr;
static uint32_t s_write_block_calls;
static uint32_t s_read_block_calls;
static uint32_t s_erase_start_count;
static uint32_t s_erased_pages[16];

void Test_Reset(void)
{
    for (uint32_t i = 0U; i < TEST_FLASH_WORDS; i++)
    {
        s_flash[i] = 0xFFFFFFFFUL;
    }

    s_cr = 0U;
    s_sr = 0U;
    s_write_block_calls = 0U;
    s_read_block_calls = 0U;
    s_erase_start_count = 0U;
    memset(s_erased_pages, 0, sizeof(s_erased_pages));
}

uint32_t TimeCore_GetTick(void)
{
    return 0U;
}

SWD_Status_t SWD_Mem_Init(void)
{
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Mem_Read32(uint32_t address, uint32_t *value)
{
    if (value == NULL) { return SWD_STATUS_INVALID_PARAM; }

    if (address == TEST_CR_ADDRESS) { *value = s_cr; return SWD_STATUS_OK; }
    if (address == TEST_SR_ADDRESS) { *value = s_sr; return SWD_STATUS_OK; }

    return SWD_STATUS_INVALID_PARAM;
}

SWD_Status_t SWD_Mem_Write32(uint32_t address, uint32_t value)
{
    if (address == TEST_CR_ADDRESS)
    {
        s_cr = value;
        if ((value & (1UL << 16U)) != 0U)
        {
            assert(s_erase_start_count < 16U);
            s_erased_pages[s_erase_start_count] = (value >> 3U) & 0x3FFUL;
            s_erase_start_count++;
        }
        return SWD_STATUS_OK;
    }

    if (address == TEST_SR_ADDRESS)
    {
        s_sr &= ~value;
        return SWD_STATUS_OK;
    }

    return SWD_STATUS_INVALID_PARAM;
}

SWD_Status_t SWD_Mem_ReadBlock(uint32_t address, uint32_t *buffer, uint32_t words)
{
    uint32_t offset;

    if ((buffer == NULL) || (address < STM32G0_FLASH_START) ||
        ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    offset = (address - STM32G0_FLASH_START) / sizeof(uint32_t);
    if ((offset > TEST_FLASH_WORDS) || (words > (TEST_FLASH_WORDS - offset)))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    memcpy(buffer, &s_flash[offset], words * sizeof(uint32_t));
    s_read_block_calls++;
    return SWD_STATUS_OK;
}

SWD_Status_t SWD_Mem_WriteBlock(uint32_t address, const uint32_t *buffer,
                                uint32_t words)
{
    uint32_t offset;

    if ((buffer == NULL) || (address < STM32G0_FLASH_START) ||
        ((address & 3UL) != 0U))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    offset = (address - STM32G0_FLASH_START) / sizeof(uint32_t);
    if ((offset > TEST_FLASH_WORDS) || (words > (TEST_FLASH_WORDS - offset)))
    {
        return SWD_STATUS_INVALID_PARAM;
    }

    memcpy(&s_flash[offset], buffer, words * sizeof(uint32_t));
    s_write_block_calls++;
    return SWD_STATUS_OK;
}

static STM32G0_FlashContext_t MakeContext(uint32_t capacity_bytes)
{
    STM32G0_FlashContext_t context =
    {
        .flash_size_bytes = 0U,
        .max_flash_bytes = TEST_FLASH_BYTES,
        .sram_size_bytes = 8UL * 1024UL,
        .page_size_bytes = STM32G0_FLASH_ERASE_UNIT,
        .bank_layout = STM32G0_BANK_LAYOUT_SINGLE
    };

    assert(STM32G0_Flash_SetSize(&context, capacity_bytes) == SWD_STATUS_OK);
    return context;
}

static void Test_SetSizeUsesContextLimits(void)
{
    STM32G0_FlashContext_t context =
    {
        .flash_size_bytes = 0U,
        .max_flash_bytes = 16UL * 1024UL,
        .sram_size_bytes = 8UL * 1024UL,
        .page_size_bytes = STM32G0_FLASH_ERASE_UNIT,
        .bank_layout = STM32G0_BANK_LAYOUT_SINGLE
    };

    assert(STM32G0_Flash_SetSize(&context, 16UL * 1024UL) == SWD_STATUS_OK);
    assert(context.flash_size_bytes == 16UL * 1024UL);

    assert(STM32G0_Flash_SetSize(&context, 32UL * 1024UL) ==
           SWD_STATUS_INVALID_PARAM);
    assert(context.flash_size_bytes == 16UL * 1024UL);

    assert(STM32G0_Flash_SetSize(&context, 16UL * 1024UL + 4UL) ==
           SWD_STATUS_INVALID_PARAM);
    assert(context.flash_size_bytes == 16UL * 1024UL);

    context.page_size_bytes = 0U;
    assert(STM32G0_Flash_SetSize(&context, 8UL * 1024UL) ==
           SWD_STATUS_INVALID_PARAM);
}

static void Test_ProgramBoundsUseRuntimeCapacity(void)
{
    STM32G0_FlashContext_t context = MakeContext(16UL * 1024UL);
    const uint32_t data[4] = { 0x12345678UL, 0xA5A55A5AUL, 0x11223344UL, 0x55667788UL };

    Test_Reset();
    assert(STM32G0_Flash_Program(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - 8UL,
           data, 2U) == SWD_STATUS_OK);
    assert(s_write_block_calls == 1U);

    assert(STM32G0_Flash_Program(&context,
           STM32G0_FLASH_START + (16UL * 1024UL),
           data, 2U) == SWD_STATUS_INVALID_PARAM);
    assert(STM32G0_Flash_Program(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - 8UL,
           data, 4U) == SWD_STATUS_INVALID_PARAM);
    assert(s_write_block_calls == 1U);
}

static void Test_VerifyBoundsUseRuntimeCapacity(void)
{
    STM32G0_FlashContext_t context = MakeContext(16UL * 1024UL);
    const uint32_t expected[2] = { 0xCAFEBABEUL, 0xFFFFFFFFUL };
    uint32_t mismatches = 99U;

    Test_Reset();
    s_flash[(16UL * 1024UL / sizeof(uint32_t)) - 1U] = expected[0];

    /* The final 32-bit word is valid; a two-word read from there is not. */
    assert(STM32G0_Flash_Verify(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - 4UL,
           expected, 1U, &mismatches) == SWD_STATUS_OK);
    assert(mismatches == 0U);
    assert(s_read_block_calls == 1U);

    mismatches = 99U;
    assert(STM32G0_Flash_Verify(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - 4UL,
           expected, 2U, &mismatches) == SWD_STATUS_INVALID_PARAM);
    assert(s_read_block_calls == 1U);

    assert(STM32G0_Flash_Verify(&context,
           STM32G0_FLASH_START + (16UL * 1024UL),
           expected, 1U, &mismatches) == SWD_STATUS_INVALID_PARAM);
    assert(s_read_block_calls == 1U);
}

static void Test_EraseRangeUsesRuntimePageGeometry(void)
{
    STM32G0_FlashContext_t context = MakeContext(16UL * 1024UL);
    const uint32_t page_size = context.page_size_bytes;

    Test_Reset();

    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START, page_size) == SWD_STATUS_OK);
    assert(s_erase_start_count == 1U);
    assert(s_erased_pages[0] == 0U);

    Test_Reset();
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + (2U * page_size),
           2U * page_size) == SWD_STATUS_OK);
    assert(s_erase_start_count == 2U);
    assert(s_erased_pages[0] == 2U);
    assert(s_erased_pages[1] == 3U);

    Test_Reset();
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - page_size,
           page_size) == SWD_STATUS_OK);
    assert(s_erase_start_count == 1U);
    assert(s_erased_pages[0] == 7U);
}

static void Test_EraseRangeUsesSelectedPageSize(void)
{
    STM32G0_FlashContext_t context = MakeContext(16UL * 1024UL);

    /*
     * Exercise the generic runtime geometry path with a synthetic 1-Kbyte
     * page configuration. This is a host logic test, not a supported-device
     * claim or silicon test.
     */
    context.page_size_bytes = 1024U;
    assert(STM32G0_Flash_SetSize(&context, 16UL * 1024UL) == SWD_STATUS_OK);

    Test_Reset();
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + 1024U, 2U * 1024U) == SWD_STATUS_OK);
    assert(s_erase_start_count == 2U);
    assert(s_erased_pages[0] == 1U);
    assert(s_erased_pages[1] == 2U);
}

static void Test_EraseRangeRejectsInvalidRangesAndGeometry(void)
{
    STM32G0_FlashContext_t context = MakeContext(16UL * 1024UL);

    Test_Reset();
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + 4U,
           context.page_size_bytes) == SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);

    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START,
           context.page_size_bytes + 4U) == SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);

    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + (16UL * 1024UL),
           context.page_size_bytes) == SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);

    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START + (16UL * 1024UL) - context.page_size_bytes,
           2U * context.page_size_bytes) == SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);

    context.bank_layout = STM32G0_BANK_LAYOUT_DUAL;
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START, context.page_size_bytes) ==
           SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);

    context.bank_layout = STM32G0_BANK_LAYOUT_SINGLE;
    context.page_size_bytes = 0U;
    assert(STM32G0_Flash_EraseRange(&context,
           STM32G0_FLASH_START, 2048U) == SWD_STATUS_INVALID_PARAM);
    assert(s_erase_start_count == 0U);
}

int main(void)
{
    Test_SetSizeUsesContextLimits();
    Test_ProgramBoundsUseRuntimeCapacity();
    Test_VerifyBoundsUseRuntimeCapacity();
    Test_EraseRangeUsesRuntimePageGeometry();
    Test_EraseRangeUsesSelectedPageSize();
    Test_EraseRangeRejectsInvalidRangesAndGeometry();

    puts("STM32G0 Flash context tests passed.");
    return 0;
}
