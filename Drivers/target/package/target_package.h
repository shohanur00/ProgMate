#ifndef TARGET_PACKAGE_H
#define TARGET_PACKAGE_H

#include <stdint.h>
#include "target_package_format.h"

/* In-memory package: metadata plus a pointer to the resident firmware array. */
typedef struct
{
    Target_PackageHeader_t metadata;
    const uint32_t *image;
} Target_ImagePackage_t;

#endif /* TARGET_PACKAGE_H */
