#ifndef USB_COMMAND_SWD_TARGET_H
#define USB_COMMAND_SWD_TARGET_H

#include "usb_command_app.h"
#include "../../target/target_flash.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * SWD-backed TARGET_INFO provider.
 *
 * The selected target descriptor must come from Target_Registry_Find() using
 * the selected package's vendor/family/algorithm identifiers. This module
 * never guesses a target family from untrusted runtime values.
 */
typedef struct
{
    const Target_Flash_t *target;
} USB_CommandSwdTargetInfo_t;

/* Bind the package-selected registered target descriptor. */
void USB_CommandSwdTargetInfo_Init(
    USB_CommandSwdTargetInfo_t *provider,
    const Target_Flash_t *selected_target);

/*
 * Prepare SWD/MEM-AP, then call the selected driver's live read_identity().
 * Requires an initialized board SWD PHY implementation behind SWD_Init().
 */
USB_CommandStatus_t USB_CommandSwdTargetInfo_Provide(
    void *context,
    USB_CommandTargetInfo_t *info);

#ifdef __cplusplus
}
#endif

#endif /* USB_COMMAND_SWD_TARGET_H */
