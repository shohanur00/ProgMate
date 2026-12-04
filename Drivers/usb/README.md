# USB Device Driver

## Design goal

This folder contains a reusable USB **device** stack. The protocol core and
class interfaces are MCU-independent C. Hardware access is provided by
controller-specific ports.

The first target is the STM32G431CBT6 USB Full-Speed device peripheral used
by ProgMate. Later STM32 families require their own controller backend where
the USB peripheral IP differs. Not every STM32 MCU contains a USB peripheral.

## Layers

- `core/`: protocol-level types, device lifecycle, controller contract, and
  USB class contract. No CMSIS or vendor HAL dependency.
- `class/`: USB class implementations such as CDC ACM, HID, and MSC.
- `config/`: portable compile-time limits.
- `port/`: MCU/controller-specific peripheral implementations.

## Current implementation status

This commit establishes the portable interfaces and lifecycle/event-routing
foundation only. It is **not yet a complete USB device stack** and must not
be connected to a host as a functioning device yet.

Not implemented yet:

1. USB standard request handling and EP0 control-transfer state machine.
2. Device/configuration/string descriptor management and enumeration.
3. STM32G4 USB peripheral backend, clocking, interrupt and endpoint FIFO logic.
4. CDC ACM class and application data interface.
5. Host-side enumeration and data-transfer validation.

## Design constraints

- No dynamic allocation by default.
- No STM32 HAL/CMSIS dependency in `core/`.
- Hardware IRQ handlers translate peripheral events into `USB_Event_t` and
  call `USB_Device_OnEvent()`.
- Class drivers receive protocol events through `USB_ClassDriver_t`.
- Controller-specific endpoint/FIFO constraints stay in the port layer.

## Initial integration

The generic core source is added to the ProgMate CMake target. No controller
backend is selected or initialized by the application in this stage.
