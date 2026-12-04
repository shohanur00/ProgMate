#include "usb_command_swd_target.h"

#include <stddef.h>
#include <string.h>

#include "../../swd/swd.h"
#include "../../swd/mem/swd_mem.h"

void USB_CommandSwdTargetInfo_Init(
    USB_CommandSwdTargetInfo_t *provider,
    const Target_Flash_t *selected_target)
{
    if (provider == NULL) return;
    provider->target = selected_target;
}

USB_CommandStatus_t USB_CommandSwdTargetInfo_Provide(
    void *context,
    USB_CommandTargetInfo_t *info)
{
    USB_CommandSwdTargetInfo_t *provider =
        (USB_CommandSwdTargetInfo_t *)context;
    Target_RuntimeInfo_t runtime;
    const Target_Flash_t *target;
    SWD_Status_t status;
    uint32_t dpidr = 0U;

    if ((provider == NULL) || (info == NULL))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    (void)memset(info, 0, sizeof(*info));

    target = provider->target;
    if ((target == NULL) || (target->ops == NULL) ||
        (target->ops->read_identity == NULL))
        return USB_COMMAND_STATUS_NOT_READY;

    /*
     * Establish a fresh debug connection. DPIDR must be the first DP read
     * after SWD connect; power-up and MEM-AP setup precede memory accesses.
     */
    status = SWD_Init();
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = SWD_Connect();
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = SWD_ReadDPIDCODE(&dpidr);
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = SWD_RequestDebugSystemPower();
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = SWD_Mem_Init();
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    (void)memset(&runtime, 0, sizeof(runtime));
    status = target->ops->read_identity(target->context, &runtime);
    if ((status != SWD_STATUS_OK) || (runtime.dp_idcode != dpidr))
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    info->vendor_id = target->vendor_id;
    info->family_id = target->family_id;
    info->algorithm_id = target->algorithm_id;
    info->runtime = runtime;

    return USB_COMMAND_STATUS_OK;
}
