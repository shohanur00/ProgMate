#ifndef TARGET_REGISTRY_H
#define TARGET_REGISTRY_H

#include <stdint.h>
#include "target_flash.h"

/**
 * @brief Find a registered target Flash driver by package identifiers.
 *
 * All three identifiers must match exactly. This permits multiple
 * algorithms to be registered for the same vendor/family in the future.
 *
 * @return Matching descriptor, or NULL when no driver is registered.
 */
const Target_Flash_t *Target_Registry_Find(
    uint16_t vendor_id,
    uint16_t family_id,
    uint16_t algorithm_id
);

/** @brief Return the number of built-in target descriptors. */
uint32_t Target_Registry_Count(void);

#endif /* TARGET_REGISTRY_H */
