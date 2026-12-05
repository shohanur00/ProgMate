/**
 * @file usb_g431_fs.c
 * @brief Register-level STM32G431 USB full-speed device backend.
 *
 * Uses the STM32G4 USB FS peripheral and its 1 KiB packet memory area.
 * The portable USB core owns Chapter 9 and class request processing.
 */
#include "usb_g431_fs.h"

#include <stddef.h>
#include <string.h>

#include "stm32g431xx.h"
#include "systemclock/systemclock.h"
#include "usb/core/usb_core.h"
#include "logger/frontend/logger.h"

#define USB_G431_EP_COUNT             8U
#define USB_G431_PMA_BYTES            1024U
#define USB_G431_EP0_MPS              64U
#define USB_G431_BTABLE_BYTES         64U
#define USB_G431_EP0_TX_PMA           0x0040U
#define USB_G431_EP0_RX_PMA           0x0080U
#define USB_G431_PMA_FIRST_FREE        0x00C0U

#define USB_G431_EP_TX_ADDR(ep)       ((uint16_t)((ep) * 8U))
#define USB_G431_EP_TX_COUNT(ep)      ((uint16_t)(((ep) * 8U) + 2U))
#define USB_G431_EP_RX_ADDR(ep)       ((uint16_t)(((ep) * 8U) + 4U))
#define USB_G431_EP_RX_COUNT(ep)      ((uint16_t)(((ep) * 8U) + 6U))

typedef struct
{
    uint8_t *buffer;
    uint16_t length;
    uint16_t transferred;
    uint16_t last_packet;
    uint8_t active;
} USB_G431_Transfer_t;

typedef struct
{
    uint16_t tx_pma;
    uint16_t rx_pma;
    uint16_t tx_mps;
    uint16_t rx_mps;
    USB_EndpointType_t type;
    uint8_t tx_open;
    uint8_t rx_open;
    USB_G431_Transfer_t tx;
    USB_G431_Transfer_t rx;
} USB_G431_Endpoint_t;

typedef struct
{
    USB_Device_t *device;
    USB_G431_Endpoint_t ep[USB_G431_EP_COUNT];
    uint16_t pma_next;
    uint8_t initialized;
} USB_G431_Context_t;

static USB_G431_Context_t g_usb;
static volatile uint32_t g_diag_reset, g_diag_ctr, g_diag_setup, g_diag_rx, g_diag_tx;
static volatile uint32_t g_diag_suspend, g_diag_wakeup, g_diag_error, g_diag_pma_overrun;
static volatile uint32_t g_diag_setup_count, g_diag_last_setup0, g_diag_last_setup1;
static volatile uint32_t g_diag_last_setup_result, g_diag_last_ep, g_diag_last_istr;
static volatile uint32_t g_diag_last_epreg, g_diag_last_rx_count;
static uint32_t g_diag_report_reset, g_diag_report_ctr, g_diag_report_setup;
static uint32_t g_diag_report_rx, g_diag_report_tx, g_diag_report_error, g_diag_report_pma_overrun;

static volatile uint16_t *USB_G431_EPReg(uint8_t ep)
{
    return (&USB->EP0R) + ((uint32_t)ep * 2U);
}

/* STM32G4 uses PMA_ACCESS = 1: PMA byte offsets map directly to bus offsets. */
static volatile uint16_t *USB_G431_PMA(uint16_t byte_offset)
{
    return (volatile uint16_t *)(USB_PMAADDR + (uint32_t)byte_offset);
}

static void USB_G431_PMAWrite16(uint16_t offset, uint16_t value)
{
    *USB_G431_PMA(offset) = value;
}

static uint16_t USB_G431_PMARead16(uint16_t offset)
{
    return *USB_G431_PMA(offset);
}

static void USB_G431_PMAWriteBuffer(uint16_t pma, const uint8_t *data,
                                    uint16_t length)
{
    uint16_t i;
    for (i = 0U; i < length; i = (uint16_t)(i + 2U))
    {
        uint16_t value = data[i];
        if ((uint16_t)(i + 1U) < length)
            value |= (uint16_t)((uint16_t)data[i + 1U] << 8U);
        USB_G431_PMAWrite16((uint16_t)(pma + i), value);
    }
}

static void USB_G431_PMAReadBuffer(uint8_t *data, uint16_t pma,
                                   uint16_t length)
{
    uint16_t i;
    for (i = 0U; i < length; i = (uint16_t)(i + 2U))
    {
        uint16_t value = USB_G431_PMARead16((uint16_t)(pma + i));
        data[i] = (uint8_t)value;
        if ((uint16_t)(i + 1U) < length)
            data[i + 1U] = (uint8_t)(value >> 8U);
    }
}

static uint16_t USB_G431_EncodeRxSize(uint16_t size)
{
    if (size <= 62U)
        return (uint16_t)(((size + 1U) / 2U) << 10U);
    return (uint16_t)(0x8000U | ((((size + 31U) / 32U) - 1U) << 10U));
}

static uint8_t USB_G431_AllocatePMA(uint16_t size, uint16_t *address)
{
    uint16_t aligned;
    if (address == NULL) return 0U;
    aligned = (uint16_t)((size + 1U) & 0xFFFEU);
    if (((uint32_t)g_usb.pma_next + aligned) > USB_G431_PMA_BYTES)
        return 0U;
    *address = g_usb.pma_next;
    g_usb.pma_next = (uint16_t)(g_usb.pma_next + aligned);
    return 1U;
}

/*
 * EPnR status and DTOG fields are toggle-on-write. This helper computes only
 * the required toggles while preserving pending CTR flags unless requested.
 */
static void USB_G431_EPUpdate(uint8_t ep, uint16_t tx_status,
                             uint16_t rx_status, uint8_t clear_rx_ctr,
                             uint8_t clear_tx_ctr, uint8_t reset_tx_toggle,
                             uint8_t reset_rx_toggle)
{
    volatile uint16_t *reg = USB_G431_EPReg(ep);
    uint16_t old = *reg;
    uint16_t value = (uint16_t)(old & USB_EPREG_MASK);

    if (clear_rx_ctr != 0U) value &= (uint16_t)~USB_EP_CTR_RX;
    else if ((old & USB_EP_CTR_RX) != 0U) value |= USB_EP_CTR_RX;
    if (clear_tx_ctr != 0U) value &= (uint16_t)~USB_EP_CTR_TX;
    else if ((old & USB_EP_CTR_TX) != 0U) value |= USB_EP_CTR_TX;

    if (reset_rx_toggle != 0U)
        value |= (uint16_t)(old & USB_EP_DTOG_RX);
    if (reset_tx_toggle != 0U)
        value |= (uint16_t)(old & USB_EP_DTOG_TX);

    value |= (uint16_t)((old & USB_EPRX_STAT) ^ rx_status);
    value |= (uint16_t)((old & USB_EPTX_STAT) ^ tx_status);
    *reg = value;
}

static void USB_G431_EPSetBase(uint8_t ep, USB_EndpointType_t type)
{
    volatile uint16_t *reg = USB_G431_EPReg(ep);
    uint16_t old = *reg;
    uint16_t hw_type = USB_EP_CONTROL;

    if (type == USB_ENDPOINT_BULK) hw_type = USB_EP_BULK;
    else if (type == USB_ENDPOINT_INTERRUPT) hw_type = USB_EP_INTERRUPT;
    else if (type == USB_ENDPOINT_ISOCHRONOUS) hw_type = USB_EP_ISOCHRONOUS;

    *reg = (uint16_t)((old & USB_EPREG_MASK & USB_EP_T_MASK) |
                      hw_type | (uint16_t)ep |
                      (old & (USB_EP_CTR_RX | USB_EP_CTR_TX)));
}

static void USB_G431_SetTxStatus(uint8_t ep, uint16_t status)
{
    USB_G431_EPUpdate(ep, status,
        (uint16_t)(*USB_G431_EPReg(ep) & USB_EPRX_STAT),
        0U, 0U, 0U, 0U);
}

static void USB_G431_SetRxStatus(uint8_t ep, uint16_t status)
{
    USB_G431_EPUpdate(ep,
        (uint16_t)(*USB_G431_EPReg(ep) & USB_EPTX_STAT),
        status, 0U, 0U, 0U, 0U);
}

static void USB_G431_WriteTxPacket(uint8_t ep)
{
    USB_G431_Endpoint_t *endpoint = &g_usb.ep[ep];
    USB_G431_Transfer_t *transfer = &endpoint->tx;
    uint16_t remaining = (uint16_t)(transfer->length - transfer->transferred);
    uint16_t packet = (remaining > endpoint->tx_mps)
                    ? endpoint->tx_mps : remaining;

    if (packet != 0U)
        USB_G431_PMAWriteBuffer(endpoint->tx_pma,
            &transfer->buffer[transfer->transferred], packet);

    USB_G431_PMAWrite16(USB_G431_EP_TX_COUNT(ep), packet);
    transfer->last_packet = packet;
    USB_G431_SetTxStatus(ep, USB_EP_TX_VALID);
}

static void USB_G431_ArmRx(uint8_t ep)
{
    USB_G431_Endpoint_t *endpoint = &g_usb.ep[ep];
    USB_G431_PMAWrite16(USB_G431_EP_RX_COUNT(ep),
                        USB_G431_EncodeRxSize(endpoint->rx_mps));
    USB_G431_SetRxStatus(ep, USB_EP_RX_VALID);
}

static USB_Status_t USB_G431_Init(void *context)
{
    USB_Device_t *device = (USB_Device_t *)context;
    uint32_t i;

    if (device == NULL) return USB_STATUS_INVALID_PARAM;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 clock registers RCC_CR=%08lX CFGR=%08lX",
             (unsigned long)RCC->CR, (unsigned long)RCC->CFGR);
    if (SystemClock_USB48_Init() == 0U)
    {
        LOG_ERROR(LOG_MODULE_SYSTEM, "USB: G431 USB48 clock validation FAILED");
        return USB_STATUS_TIMEOUT;
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 USB48 clock validation PASS");

    (void)memset(&g_usb, 0, sizeof(g_usb));
    g_usb.device = device;
    g_usb.pma_next = USB_G431_PMA_FIRST_FREE;

    /* GPIOA PA11/PA12: USB_DM/USB_DP, alternate function 10. */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    (void)RCC->AHB2ENR;
    GPIOA->MODER = (GPIOA->MODER & ~((3UL << 22U) | (3UL << 24U))) |
                   (2UL << 22U) | (2UL << 24U);
    GPIOA->OTYPER &= ~((1UL << 11U) | (1UL << 12U));
    GPIOA->OSPEEDR = (GPIOA->OSPEEDR & ~((3UL << 22U) | (3UL << 24U))) |
                     (3UL << 22U) | (3UL << 24U);
    GPIOA->PUPDR &= ~((3UL << 22U) | (3UL << 24U));
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~((0xFUL << 12U) | (0xFUL << 16U))) |
                   (10UL << 12U) | (10UL << 16U);

    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 GPIO MODER=%08lX AFRH=%08lX IDR=%08lX",
             (unsigned long)GPIOA->MODER, (unsigned long)GPIOA->AFR[1],
             (unsigned long)GPIOA->IDR);
    RCC->APB1ENR1 |= RCC_APB1ENR1_USBEN;
    (void)RCC->APB1ENR1;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 peripheral clock enabled APB1ENR1=%08lX",
             (unsigned long)RCC->APB1ENR1);

    USB->BCDR &= (uint16_t)~USB_BCDR_DPPU;
    USB->CNTR = USB_CNTR_FRES;
    USB->CNTR = 0U;
    for (i = 0U; i < 512U; i++)
        USB_G431_PMAWrite16((uint16_t)(i * 2U), 0U);

    USB->ISTR = 0U;
    USB->BTABLE = 0U;
    USB->DADDR = USB_DADDR_EF;
    g_usb.ep[0].tx_pma = USB_G431_EP0_TX_PMA;
    g_usb.ep[0].rx_pma = USB_G431_EP0_RX_PMA;
    g_usb.ep[0].tx_mps = USB_G431_EP0_MPS;
    g_usb.ep[0].rx_mps = USB_G431_EP0_MPS;
    USB_G431_PMAWrite16(USB_G431_EP_TX_ADDR(0U), USB_G431_EP0_TX_PMA);
    USB_G431_PMAWrite16(USB_G431_EP_RX_ADDR(0U), USB_G431_EP0_RX_PMA);
    USB_G431_PMAWrite16(USB_G431_EP_RX_COUNT(0U),
                        USB_G431_EncodeRxSize(USB_G431_EP0_MPS));

    USB->CNTR = USB_CNTR_CTRM | USB_CNTR_RESETM | USB_CNTR_SUSPM |
                USB_CNTR_WKUPM | USB_CNTR_ERRM | USB_CNTR_PMAOVRM;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 core ready CNTR=%04X ISTR=%04X DADDR=%04X BCDR=%04X BTABLE=%04X",
             (unsigned int)USB->CNTR, (unsigned int)USB->ISTR,
             (unsigned int)USB->DADDR, (unsigned int)USB->BCDR,
             (unsigned int)USB->BTABLE);

    /*
     * Match the proven F401 backend initialization order:
     * mark the controller ready and clear stale NVIC pending state BEFORE
     * enabling the interrupt lines. Otherwise an already-pending USB source
     * can continuously re-enter an ISR that returns while initialized == 0,
     * preventing this init routine from ever reaching its next instruction.
     */
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 IRQ setup BEGIN");
    NVIC_DisableIRQ(USB_LP_IRQn);
    NVIC_DisableIRQ(USB_HP_IRQn);
    NVIC_DisableIRQ(USBWakeUp_IRQn);

    NVIC_SetPriority(USB_LP_IRQn, 5U);
    NVIC_SetPriority(USB_HP_IRQn, 5U);
    NVIC_SetPriority(USBWakeUp_IRQn, 5U);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 IRQ priorities configured");

    /* Drop stale peripheral flags before clearing the NVIC latches. */
    USB->ISTR = 0U;
    (void)USB->ISTR;
    NVIC_ClearPendingIRQ(USB_LP_IRQn);
    NVIC_ClearPendingIRQ(USB_HP_IRQn);
    NVIC_ClearPendingIRQ(USBWakeUp_IRQn);

    /* Same critical ordering used by F401: handler must see ready == 1. */
    g_usb.initialized = 1U;

    NVIC_EnableIRQ(USB_LP_IRQn);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 USB_LP IRQ enabled");
    NVIC_EnableIRQ(USB_HP_IRQn);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 USB_HP IRQ enabled");
    NVIC_EnableIRQ(USBWakeUp_IRQn);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 WakeUp IRQ enabled");

    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 IRQ readback ISER LP=%08lX HP=%08lX WKUP=%08lX ISTR=%04X CNTR=%04X",
             (unsigned long)NVIC->ISER[USB_LP_IRQn >> 5U],
             (unsigned long)NVIC->ISER[USB_HP_IRQn >> 5U],
             (unsigned long)NVIC->ISER[USBWakeUp_IRQn >> 5U],
             (unsigned int)USB->ISTR, (unsigned int)USB->CNTR);
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 HAL init COMPLETE");
    return USB_STATUS_OK;
}

static void USB_G431_Deinit(void *context)
{
    (void)context;
    USB->BCDR &= (uint16_t)~USB_BCDR_DPPU;
    USB->CNTR = USB_CNTR_FRES;
    NVIC_DisableIRQ(USB_LP_IRQn);
    NVIC_DisableIRQ(USB_HP_IRQn);
    NVIC_DisableIRQ(USBWakeUp_IRQn);
    g_usb.initialized = 0U;
    g_usb.device = NULL;
}

static USB_Status_t USB_G431_Connect(void *context)
{
    (void)context;
    if (g_usb.initialized == 0U) return USB_STATUS_NOT_INITIALIZED;
    USB->DADDR = USB_DADDR_EF;
    USB->BCDR |= USB_BCDR_DPPU;
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 pull-up CONNECT DADDR=%04X BCDR=%04X",
             (unsigned int)USB->DADDR, (unsigned int)USB->BCDR);
    return USB_STATUS_OK;
}

static void USB_G431_Disconnect(void *context)
{
    (void)context;
    USB->BCDR &= (uint16_t)~USB_BCDR_DPPU;
}

static USB_Status_t USB_G431_SetAddress(void *context, uint8_t address)
{
    (void)context;
    if (address > 127U) return USB_STATUS_INVALID_PARAM;
    USB->DADDR = (uint16_t)(USB_DADDR_EF | address);
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_EndpointOpen(void *context, uint8_t address,
    USB_EndpointType_t type, uint16_t max_packet_size, uint8_t interval)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    USB_G431_Endpoint_t *endpoint;
    uint16_t *pma;
    (void)context;
    (void)interval;

    if ((ep >= USB_G431_EP_COUNT) || (max_packet_size == 0U) ||
        (max_packet_size > 64U) ||
        ((ep == 0U) && (type != USB_ENDPOINT_CONTROL)) ||
        ((ep != 0U) && (type == USB_ENDPOINT_CONTROL)))
        return USB_STATUS_INVALID_PARAM;

    endpoint = &g_usb.ep[ep];
    if ((endpoint->tx_open != 0U || endpoint->rx_open != 0U) &&
        (endpoint->type != type))
        return USB_STATUS_ERROR;

    if (ep == 0U)
    {
        if (in != 0U)
        {
            endpoint->tx_mps = max_packet_size;
            endpoint->tx_open = 1U;
        }
        else
        {
            endpoint->rx_mps = max_packet_size;
            endpoint->rx_open = 1U;
        }
    }
    else if (in != 0U)
    {
        if (endpoint->tx_open != 0U) return USB_STATUS_BUSY;
        if (endpoint->tx_pma == 0U &&
            USB_G431_AllocatePMA(max_packet_size, &endpoint->tx_pma) == 0U)
            return USB_STATUS_NO_MEMORY;
        endpoint->tx_mps = max_packet_size;
        endpoint->tx_open = 1U;
    }
    else
    {
        if (endpoint->rx_open != 0U) return USB_STATUS_BUSY;
        if (endpoint->rx_pma == 0U &&
            USB_G431_AllocatePMA(max_packet_size, &endpoint->rx_pma) == 0U)
            return USB_STATUS_NO_MEMORY;
        endpoint->rx_mps = max_packet_size;
        endpoint->rx_open = 1U;
    }

    endpoint->type = type;
    USB_G431_EPSetBase(ep, type);
    if (in != 0U)
    {
        pma = &endpoint->tx_pma;
        USB_G431_PMAWrite16(USB_G431_EP_TX_ADDR(ep), *pma);
        USB_G431_PMAWrite16(USB_G431_EP_TX_COUNT(ep), 0U);
        USB_G431_EPUpdate(ep, USB_EP_TX_NAK,
            (uint16_t)(*USB_G431_EPReg(ep) & USB_EPRX_STAT),
            0U, 0U, 1U, 0U);
    }
    else
    {
        pma = &endpoint->rx_pma;
        USB_G431_PMAWrite16(USB_G431_EP_RX_ADDR(ep), *pma);
        USB_G431_PMAWrite16(USB_G431_EP_RX_COUNT(ep),
                            USB_G431_EncodeRxSize(max_packet_size));
        USB_G431_EPUpdate(ep,
            (uint16_t)(*USB_G431_EPReg(ep) & USB_EPTX_STAT),
            (ep == 0U) ? USB_EP_RX_VALID : USB_EP_RX_NAK,
            0U, 0U, 0U, 1U);
    }
    LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 EP OPEN addr=%02X type=%u MPS=%u TX_PMA=%04X RX_PMA=%04X EPREG=%04X PMA_NEXT=%04X",
             (unsigned int)address, (unsigned int)type,
             (unsigned int)max_packet_size,
             (unsigned int)endpoint->tx_pma,
             (unsigned int)endpoint->rx_pma,
             (unsigned int)*USB_G431_EPReg(ep),
             (unsigned int)g_usb.pma_next);
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_EndpointClose(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    USB_G431_Endpoint_t *endpoint;
    (void)context;
    if (ep >= USB_G431_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    endpoint = &g_usb.ep[ep];

    if (in != 0U)
    {
        endpoint->tx.active = 0U;
        endpoint->tx_open = 0U;
        USB_G431_SetTxStatus(ep, USB_EP_TX_DIS);
    }
    else
    {
        endpoint->rx.active = 0U;
        endpoint->rx_open = 0U;
        USB_G431_SetRxStatus(ep, USB_EP_RX_DIS);
    }
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_TransferSubmit(void *context, uint8_t address,
    uint8_t *buffer, uint16_t length)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    USB_G431_Endpoint_t *endpoint;
    USB_G431_Transfer_t *transfer;
    (void)context;

    if (ep >= USB_G431_EP_COUNT || (buffer == NULL && length != 0U))
        return USB_STATUS_INVALID_PARAM;
    endpoint = &g_usb.ep[ep];
    transfer = (in != 0U) ? &endpoint->tx : &endpoint->rx;
    if (((in != 0U) && endpoint->tx_open == 0U) ||
        ((in == 0U) && endpoint->rx_open == 0U))
        return USB_STATUS_NOT_INITIALIZED;
    if (transfer->active != 0U) return USB_STATUS_BUSY;

    transfer->buffer = buffer;
    transfer->length = length;
    transfer->transferred = 0U;
    transfer->last_packet = 0U;
    transfer->active = 1U;

    if (in != 0U) USB_G431_WriteTxPacket(ep);
    else USB_G431_ArmRx(ep);
    if (ep != 0U)
    {
        LOG_INFO(LOG_MODULE_SYSTEM, "USB: G431 EP TRANSFER SUBMIT addr=%02X len=%u MPS=%u",
                 (unsigned int)address, (unsigned int)length,
                 (unsigned int)((in != 0U) ? endpoint->tx_mps : endpoint->rx_mps));
    }
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_EndpointStall(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    (void)context;
    if (ep >= USB_G431_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    if ((address & 0x80U) != 0U)
        USB_G431_SetTxStatus(ep, USB_EP_TX_STALL);
    else
        USB_G431_SetRxStatus(ep, USB_EP_RX_STALL);
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_EndpointClearStall(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    (void)context;
    if (ep >= USB_G431_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    if ((address & 0x80U) != 0U)
        USB_G431_EPUpdate(ep, USB_EP_TX_NAK,
            (uint16_t)(*USB_G431_EPReg(ep) & USB_EPRX_STAT),
            0U, 0U, 1U, 0U);
    else
        USB_G431_EPUpdate(ep,
            (uint16_t)(*USB_G431_EPReg(ep) & USB_EPTX_STAT),
            USB_EP_RX_NAK, 0U, 0U, 0U, 1U);
    return USB_STATUS_OK;
}

static USB_Status_t USB_G431_TransferCancel(void *context, uint8_t address)
{
    uint8_t ep = (uint8_t)(address & 0x0FU);
    uint8_t in = (uint8_t)((address & 0x80U) != 0U);
    USB_G431_Endpoint_t *endpoint;
    (void)context;
    if (ep >= USB_G431_EP_COUNT) return USB_STATUS_INVALID_PARAM;
    endpoint = &g_usb.ep[ep];
    if (in != 0U)
    {
        endpoint->tx.active = 0U;
        if (endpoint->tx_open != 0U)
            USB_G431_SetTxStatus(ep, USB_EP_TX_NAK);
    }
    else
    {
        endpoint->rx.active = 0U;
        if (endpoint->rx_open != 0U)
            USB_G431_SetRxStatus(ep, USB_EP_RX_NAK);
    }
    return USB_STATUS_OK;
}

static void USB_G431_HandleSetup(uint8_t ep)
{
    uint8_t raw[8];
    USB_Event_t event;
    USB_G431_Endpoint_t *endpoint = &g_usb.ep[ep];

    USB_G431_PMAReadBuffer(raw, endpoint->rx_pma, 8U);
    g_diag_setup++;
    g_diag_setup_count++;
    g_diag_last_setup0 = (uint32_t)raw[0] | ((uint32_t)raw[1] << 8U) |
                         ((uint32_t)raw[2] << 16U) | ((uint32_t)raw[3] << 24U);
    g_diag_last_setup1 = (uint32_t)raw[4] | ((uint32_t)raw[5] << 8U) |
                         ((uint32_t)raw[6] << 16U) | ((uint32_t)raw[7] << 24U);
    g_diag_last_ep = ep;
    g_diag_last_epreg = *USB_G431_EPReg(ep);
    /*
     * The USB peripheral has already applied the SETUP-token toggle rules:
     * DTOG_RX = DATA0 and DTOG_TX = DATA1. Preserve both values. In
     * particular, clearing DTOG_TX here would make the device's first
     * descriptor DATA packet use DATA0 and cause host enumeration retries.
     */
    USB_G431_EPUpdate(ep,
        (uint16_t)(*USB_G431_EPReg(ep) & USB_EPTX_STAT),
        USB_EP_RX_NAK, 1U, 0U, 0U, 0U);

    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_SETUP;
    event.endpoint_address = 0U;
    event.setup.bmRequestType = raw[0];
    event.setup.bRequest = raw[1];
    event.setup.wValue = (uint16_t)raw[2] | ((uint16_t)raw[3] << 8U);
    event.setup.wIndex = (uint16_t)raw[4] | ((uint16_t)raw[5] << 8U);
    event.setup.wLength = (uint16_t)raw[6] | ((uint16_t)raw[7] << 8U);
    g_diag_last_setup_result = (uint32_t)USB_Core_OnEvent(g_usb.device, &event);

    /* Keep SETUP reception enabled whenever no control OUT transfer is armed. */
    if (endpoint->rx.active == 0U)
        USB_G431_SetRxStatus(ep, USB_EP_RX_VALID);
}

static void USB_G431_HandleRx(uint8_t ep)
{
    USB_G431_Endpoint_t *endpoint = &g_usb.ep[ep];
    USB_G431_Transfer_t *transfer = &endpoint->rx;
    uint16_t count = (uint16_t)(USB_G431_PMARead16(
        USB_G431_EP_RX_COUNT(ep)) & 0x03FFU);
    uint16_t remaining;
    uint8_t complete;
    USB_Event_t event;

    USB_G431_EPUpdate(ep,
        (uint16_t)(*USB_G431_EPReg(ep) & USB_EPTX_STAT),
        USB_EP_RX_NAK, 1U, 0U, 0U, 0U);

    g_diag_rx++;
    g_diag_last_ep = ep;
    g_diag_last_epreg = *USB_G431_EPReg(ep);
    g_diag_last_rx_count = count;
    if (transfer->active == 0U) return;
    remaining = (uint16_t)(transfer->length - transfer->transferred);
    if (count > remaining) count = remaining;
    if (count != 0U)
        USB_G431_PMAReadBuffer(&transfer->buffer[transfer->transferred],
                              endpoint->rx_pma, count);
    transfer->transferred = (uint16_t)(transfer->transferred + count);

    complete = (uint8_t)((count < endpoint->rx_mps) ||
                         (transfer->transferred >= transfer->length));
    if (complete == 0U)
    {
        USB_G431_ArmRx(ep);
        return;
    }

    transfer->active = 0U;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_OUT;
    event.endpoint_address = ep;
    event.data_length = transfer->transferred;
    event.data = transfer->buffer;
    (void)USB_Core_OnEvent(g_usb.device, &event);
}

static void USB_G431_HandleTx(uint8_t ep)
{
    USB_G431_Endpoint_t *endpoint = &g_usb.ep[ep];
    USB_G431_Transfer_t *transfer = &endpoint->tx;
    USB_Event_t event;

    USB_G431_EPUpdate(ep, USB_EP_TX_NAK,
        (uint16_t)(*USB_G431_EPReg(ep) & USB_EPRX_STAT),
        0U, 1U, 0U, 0U);

    g_diag_tx++;
    g_diag_last_ep = ep;
    g_diag_last_epreg = *USB_G431_EPReg(ep);
    if (transfer->active == 0U) return;
    transfer->transferred = (uint16_t)(transfer->transferred +
                                       transfer->last_packet);
    if (transfer->transferred < transfer->length)
    {
        USB_G431_WriteTxPacket(ep);
        return;
    }

    transfer->active = 0U;
    (void)memset(&event, 0, sizeof(event));
    event.type = USB_EVENT_DATA_IN;
    event.endpoint_address = (uint8_t)(0x80U | ep);
    event.data_length = transfer->transferred;
    (void)USB_Core_OnEvent(g_usb.device, &event);
}

static void USB_G431_IRQHandler(void *context)
{
    uint16_t istr;
    uint32_t guard = 0U;
    (void)context;
    if (g_usb.initialized == 0U || g_usb.device == NULL) return;

    /* A bus reset invalidates all endpoint transactions; recover it first. */
    istr = USB->ISTR;
    g_diag_last_istr = istr;
    if ((istr & USB_ISTR_RESET) != 0U)
    {
        USB_Event_t reset_event;
        g_diag_reset++;
        uint32_t i;
        USB->ISTR = (uint16_t)~USB_ISTR_RESET;
        for (i = 0U; i < USB_G431_EP_COUNT; i++)
        {
            g_usb.ep[i].tx.active = 0U;
            g_usb.ep[i].rx.active = 0U;
            g_usb.ep[i].tx_open = 0U;
            g_usb.ep[i].rx_open = 0U;
        }
        USB->DADDR = USB_DADDR_EF;
        USB->BTABLE = 0U;
        (void)memset(&reset_event, 0, sizeof(reset_event));
        reset_event.type = USB_EVENT_BUS_RESET;
        reset_event.speed = USB_SPEED_FULL;
        (void)USB_Core_OnEvent(g_usb.device, &reset_event);
        return;
    }

    while (((istr = USB->ISTR) & USB_ISTR_CTR) != 0U && guard++ < 32U)
    {
        uint8_t ep = (uint8_t)(istr & USB_ISTR_EP_ID);
        g_diag_ctr++;
        g_diag_last_istr = istr;
        uint8_t out = (uint8_t)((istr & USB_ISTR_DIR) != 0U);
        uint16_t ep_reg = *USB_G431_EPReg(ep);
        g_diag_last_ep = ep;
        g_diag_last_epreg = ep_reg;

        if (out != 0U)
        {
            if ((ep_reg & USB_EP_SETUP) != 0U)
                USB_G431_HandleSetup(ep);
            else
                USB_G431_HandleRx(ep);
        }
        else
        {
            USB_G431_HandleTx(ep);
        }
    }

    istr = USB->ISTR;
    if ((istr & USB_ISTR_SUSP) != 0U)
    {
        USB_Event_t event = {0};
        g_diag_suspend++;
        USB->ISTR = (uint16_t)~USB_ISTR_SUSP;
        event.type = USB_EVENT_SUSPEND;
        (void)USB_Core_OnEvent(g_usb.device, &event);
    }
    istr = USB->ISTR;
    if ((istr & USB_ISTR_WKUP) != 0U)
    {
        USB_Event_t event = {0};
        g_diag_wakeup++;
        USB->ISTR = (uint16_t)~USB_ISTR_WKUP;
        event.type = USB_EVENT_RESUME;
        (void)USB_Core_OnEvent(g_usb.device, &event);
    }
    istr = USB->ISTR;
    if ((istr & USB_ISTR_ERR) != 0U)
    {
        g_diag_error++;
        USB->ISTR = (uint16_t)~USB_ISTR_ERR;
    }
    istr = USB->ISTR;
    if ((istr & USB_ISTR_PMAOVR) != 0U)
    {
        g_diag_pma_overrun++;
        USB->ISTR = (uint16_t)~USB_ISTR_PMAOVR;
    }
}

static const USB_HAL_Driver_t g_usb_g431_driver =
{
    USB_G431_Init,
    USB_G431_Deinit,
    USB_G431_Connect,
    USB_G431_Disconnect,
    USB_G431_SetAddress,
    USB_G431_EndpointOpen,
    USB_G431_EndpointClose,
    USB_G431_TransferSubmit,
    USB_G431_EndpointStall,
    USB_G431_EndpointClearStall,
    USB_G431_IRQHandler,
    USB_G431_TransferCancel
};

void USB_G431_FS_DebugPoll(void)
{
    uint32_t reset = g_diag_reset, ctr = g_diag_ctr;
    uint32_t setup = g_diag_setup, rx = g_diag_rx, tx = g_diag_tx;
    uint32_t error = g_diag_error, pma = g_diag_pma_overrun;
    if ((reset != g_diag_report_reset) || (ctr != g_diag_report_ctr) ||
        (setup != g_diag_report_setup) || (rx != g_diag_report_rx) ||
        (tx != g_diag_report_tx) || (error != g_diag_report_error) ||
        (pma != g_diag_report_pma_overrun))
    {
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB EVT reset=%lu ctr=%lu setup=%lu rx=%lu tx=%lu suspend=%lu wake=%lu err=%lu pmaovr=%lu",
                 (unsigned long)reset, (unsigned long)ctr, (unsigned long)setup,
                 (unsigned long)rx, (unsigned long)tx,
                 (unsigned long)g_diag_suspend, (unsigned long)g_diag_wakeup,
                 (unsigned long)error, (unsigned long)pma);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB REG ISTR=%04lX CNTR=%04lX DADDR=%04lX BCDR=%04lX BTABLE=%04lX EP%luR=%04lX RXCOUNT=%lu PMA_NEXT=%04lX",
                 (unsigned long)g_diag_last_istr, (unsigned long)USB->CNTR,
                 (unsigned long)USB->DADDR, (unsigned long)USB->BCDR,
                 (unsigned long)USB->BTABLE, (unsigned long)g_diag_last_ep,
                 (unsigned long)g_diag_last_epreg, (unsigned long)g_diag_last_rx_count,
                 (unsigned long)g_usb.pma_next);
        LOG_INFO(LOG_MODULE_SYSTEM,
                 "USB SETUP #%lu: %02lX %02lX %04lX %04lX %04lX result=%lu",
                 (unsigned long)g_diag_setup_count,
                 (unsigned long)(g_diag_last_setup0 & 0xFFUL),
                 (unsigned long)((g_diag_last_setup0 >> 8U) & 0xFFUL),
                 (unsigned long)((g_diag_last_setup0 >> 16U) & 0xFFFFUL),
                 (unsigned long)(g_diag_last_setup1 & 0xFFFFUL),
                 (unsigned long)((g_diag_last_setup1 >> 16U) & 0xFFFFUL),
                 (unsigned long)g_diag_last_setup_result);
        g_diag_report_reset = reset; g_diag_report_ctr = ctr;
        g_diag_report_setup = setup; g_diag_report_rx = rx;
        g_diag_report_tx = tx; g_diag_report_error = error;
        g_diag_report_pma_overrun = pma;
    }
}

const USB_HAL_Driver_t *USB_G431_FS_GetDriver(void)
{
    return &g_usb_g431_driver;
}

void USB_LP_IRQHandler(void)
{
    USB_G431_IRQHandler(NULL);
}

void USB_HP_IRQHandler(void)
{
    USB_G431_IRQHandler(NULL);
}

void USBWakeUP_IRQHandler(void)
{
    USB_G431_IRQHandler(NULL);
}
