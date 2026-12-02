#ifndef TARGET_IMAGE_H
#define TARGET_IMAGE_H

#include <stdint.h>
#include "../../target/package/target_package_format.h"

#define G_TARGET_IMAGE_BYTES   (32UL * 1024UL)
#define G_TARGET_IMAGE_WORDS   (G_TARGET_IMAGE_BYTES / 4UL)

typedef struct
{
    Target_PackageHeader_t metadata;
    const uint32_t *image;
} Target_ImagePackage_t;

extern const uint32_t g_target_image[G_TARGET_IMAGE_WORDS];
extern const Target_ImagePackage_t g_target_package;

#endif /* TARGET_IMAGE_H */
