# USB controller ports

Hardware-specific controller implementations belong below this directory.

Planned first port:

- `stm32/g4`: STM32G4 USB Full-Speed device peripheral for the ProgMate
  STM32G431CBT6 controller.

Future ports may include STM32 OTG FS/HS controllers used by selected F4/H7
devices. These are separate backends because their register, FIFO, endpoint,
and interrupt models differ.

A port implements the operations declared in
`../core/usb_controller.h`. It may include CMSIS device headers internally;
the portable core must not include them.
