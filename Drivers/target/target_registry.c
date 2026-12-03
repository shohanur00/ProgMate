#include <stddef.h>

#include "target_registry.h"
#include "stm32/stm32g0/stm32g0_target.h"
#include "stm32/stm32f4/stm32f4_target.h"

/*
 * Built-in target driver table.
 *
 * Entries are matched by vendor, family, and algorithm ID. A family may
 * have multiple entries when it provides multiple Flash algorithms.
 */
static const Target_Flash_t * const s_targets[] =
{
    &STM32G0_FlashTarget,
    &STM32F4_FlashTarget
};

#define TARGET_REGISTRY_COUNT \
    ((uint32_t)(sizeof(s_targets) / sizeof(s_targets[0])))

const Target_Flash_t *Target_Registry_Find(
    uint16_t vendor_id,
    uint16_t family_id,
    uint16_t algorithm_id)
{
    uint32_t i;

    for (i = 0U; i < TARGET_REGISTRY_COUNT; i++)
    {
        const Target_Flash_t *target = s_targets[i];

        if ((target == NULL) || (target->ops == NULL))
        {
            continue;
        }

        if ((target->vendor_id == vendor_id) &&
            (target->family_id == family_id) &&
            (target->algorithm_id == algorithm_id))
        {
            return target;
        }
    }

    return NULL;
}

uint32_t Target_Registry_Count(void)
{
    return TARGET_REGISTRY_COUNT;
}
