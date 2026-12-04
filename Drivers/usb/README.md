# USB Device Driver

The USB stack is split into a portable device core, USB class drivers, and
controller-specific backends.

## STM32G431 USB FS implementation

- `hal/stm32g4/usb_g431_fs.c` implements the STM32G431 full-speed device
  controller using the on-chip USB FS peripheral and packet memory area.
- USB_DM/USB_DP use PA11/PA12 (AF10).
- `SystemClock_USB48_Init()` selects HSI48 for CLK48 and configures CRS
  synchronization from USB SOF without changing the 170 MHz SYSCLK.
- The backend handles bus reset, EP0 SETUP, packet-memory transfers, endpoint
  status/toggle fields, suspend/resume and transfer completion.
- `usb_device_app.c` composes the backend, USB Chapter 9 core, CDC ACM
  descriptors/class and the existing ProgMate command protocol.
- CDC data uses bulk OUT EP2 and bulk IN EP2. The optional interrupt
  notification endpoint is omitted because this first CDC implementation does
  not send serial-state notifications.

## CDC ACM host interface

The device exposes:
- CDC control interface 0 (Communications class / ACM subclass).
- CDC data interface 1.
- Bulk OUT endpoint `0x02` and bulk IN endpoint `0x82`, 64-byte packets.
- SET_LINE_CODING, GET_LINE_CODING and SET_CONTROL_LINE_STATE requests.
- The ProgMate framed command protocol over the virtual COM port.

The command protocol currently implements INFO and TARGET_INFO. Target
programming commands remain unimplemented in the USB command dispatcher.

## USB identity warning

The current bench-test fallback uses VID `0xFFFF` / PID `0x0001`.
VID `0xFFFF` is reserved for testing and is not a production identity.
Set `PROGMATE_USB_VID` and `PROGMATE_USB_PID` to legitimately assigned
values before distributing hardware or firmware.

## Validation status

The backend and CDC integration are committed, but have not yet been compiled
with the user's local ARM toolchain or validated on a physical STM32G431 board.
Do not treat Windows enumeration or COM-port operation as confirmed until
hardware testing succeeds.
