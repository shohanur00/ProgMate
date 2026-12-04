cmake_minimum_required(VERSION 3.16)
project(ProgMateUsbCdcClassTests C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_executable(test_usb_cdc_class
    test_cdc_acm.c
    ../../../Drivers/usb/class/cdc/cdc_acm.c
    ../../../Drivers/usb/core/usb_device.c
    ../../../Drivers/usb/core/usb_endpoint.c
    ../../../Drivers/usb/core/usb_control.c)
target_include_directories(test_usb_cdc_class PRIVATE ../../../Drivers)
target_compile_options(test_usb_cdc_class PRIVATE -Wall -Wextra -Werror)
enable_testing()
add_test(NAME usb_cdc_class_tests COMMAND test_usb_cdc_class)
