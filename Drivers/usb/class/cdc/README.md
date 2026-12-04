# USB CDC ACM

CDC ACM is the USB virtual COM-port transport planned for ProgMate.

## Descriptor foundation

- `cdc_descriptors.c/.h` provides USB 2.0 full-speed device, configuration,
  IAD, CDC functional, endpoint and string descriptors.
- Configuration 1 exposes CDC control interface 0 and data interface 1.
- Notification IN endpoint: `0x81` (interrupt, 8-byte maximum packet).
- Data OUT endpoint: `0x02` (bulk, 64-byte maximum packet).
- Data IN endpoint: `0x82` (bulk, 64-byte maximum packet).
- VID, PID and release number are supplied by `CDC_DescriptorIdentity_t`.
  The library does not assign production VID/PID values.
- String inputs are ASCII and encoded as UTF-16LE for language ID `0x0409`.

## Remaining work

1. CDC class lifecycle and SET/GET_LINE_CODING, SET_CONTROL_LINE_STATE.
2. Bulk endpoint lifecycle and non-blocking RX/TX stream buffers.
3. Host tests for requests, transfers and reset recovery.
4. STM32G431 USB FS HAL backend and physical enumeration.

Descriptors alone do not constitute a complete CDC transport and are not
production-ready until class requests, transfers and hardware enumeration pass.
