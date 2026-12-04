cmake_minimum_required(VERSION 3.16)
project(ProgMateUsbControlHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(test_usb_control
    test_usb_control.c
    ../../../Drivers/usb/core/usb_device.c
    ../../../Drivers/usb/core/usb_endpoint.c
    ../../../Drivers/usb/core/usb_control.c
)

target_include_directories(test_usb_control PRIVATE
    ../../../Drivers
)

target_compile_options(test_usb_control PRIVATE
    -Wall -Wextra -Werror
)

enable_testing()
add_test(NAME usb_control_tests COMMAND test_usb_control)
