cmake_minimum_required(VERSION 3.16)
project(ProgMateUsbCommandCdcTests C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_executable(test_usb_command_cdc
    test_usb_command_cdc.c
    ../../../Drivers/usb/app/usb_command_cdc.c
    ../../../Drivers/usb/app/usb_command.c)
target_include_directories(test_usb_command_cdc PRIVATE ../../../Drivers)
target_compile_options(test_usb_command_cdc PRIVATE -Wall -Wextra -Werror)
enable_testing()
add_test(NAME usb_command_cdc_tests COMMAND test_usb_command_cdc)
