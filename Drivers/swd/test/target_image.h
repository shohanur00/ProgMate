#ifndef TARGET_IMAGE_H
#define TARGET_IMAGE_H

#include <stdint.h>
#include "../../target/package/target_package.h"

#define G_TARGET_IMAGE_BYTES        (32UL * 1024UL)
#define G_TARGET_IMAGE_WORDS        (G_TARGET_IMAGE_BYTES / 4UL)
#define G_TARGET_IMAGE_SOURCE_BYTES G_TARGET_IMAGE_BYTES

extern const uint32_t g_target_image[G_TARGET_IMAGE_WORDS];
extern const Target_ImagePackage_t g_target_package;
extern const Target_ImagePackage_t g_target_package_f4;

#endif /* TARGET_IMAGE_H */
