cmake_minimum_required(VERSION 3.16)
project(ProgMateUsbCdcDescriptorTests C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_executable(test_usb_cdc_descriptors
    test_cdc_descriptors.c
    ../../../Drivers/usb/class/cdc/cdc_descriptors.c)
target_include_directories(test_usb_cdc_descriptors PRIVATE ../../../Drivers)
target_compile_options(test_usb_cdc_descriptors PRIVATE -Wall -Wextra -Werror)
enable_testing()
add_test(NAME usb_cdc_descriptor_tests COMMAND test_usb_cdc_descriptors)
