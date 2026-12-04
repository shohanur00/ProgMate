# USB Device Driver

The directory is organized into `core/`, `class/`, `hal/`, and `config/`.
The protocol core is MCU-independent; controller-specific code belongs in HAL
backends. The first hardware target is STM32G431 USB Full-Speed.

## Implemented foundation

- Device lifecycle and class-driver event dispatch.
- Endpoint registry and HAL operation dispatch.
- EP0 setup dispatch and a basic control-transfer state machine.
- Standard requests: GET_DESCRIPTOR (application descriptor callback),
  SET_ADDRESS, GET_STATUS, GET/SET_CONFIGURATION, SET/CLEAR_FEATURE for
  endpoint halt.
- Application hooks for descriptor lookup, non-standard setup requests and
  configuration changes.

## Current limitations

This is still not a complete or hardware-tested USB device stack. The HAL
backend must implement packet-level EP0 behavior, setup packet decoding,
transfer completion events, endpoint-zero data/status sequencing, and address
register timing. The current EP0 engine supports device-to-host descriptor data
and no-data standard requests; control OUT data stages and class-specific data
stages are not implemented yet. Interface alternate settings, remote-wakeup
feature requests, descriptor validation, and full Chapter 9 state/request
validation remain to be added. No STM32G4 backend or CDC ACM transport exists
yet.

Do not enable this stack in production firmware until a hardware backend is
implemented and enumeration is validated with a USB host.
