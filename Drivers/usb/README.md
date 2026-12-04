# USB Device Driver

The directory is organized into `core/`, `class/`, `hal/`, and `config/` as requested. The protocol core is MCU-independent; controller-specific code belongs in HAL backends. The first target is STM32G431 USB Full-Speed. CDC ACM is the first planned class, followed by HID and MSC.

Current code provides lifecycle, endpoint bookkeeping, HAL contract and event dispatch only. EP0 control transfers, standard requests, descriptors, enumeration, STM32G4 backend and CDC data transport are not implemented yet. This is not yet a working USB device stack.
