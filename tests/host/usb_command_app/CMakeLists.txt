cmake_minimum_required(VERSION 3.16)
project(ProgMateUsbCommandAppTests C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(test_usb_command_app
    test_usb_command_app.c
    ../../../Drivers/usb/app/usb_command_app.c)

target_include_directories(test_usb_command_app PRIVATE ../../../Drivers)
target_compile_options(test_usb_command_app PRIVATE -Wall -Wextra -Werror)

enable_testing()
add_test(NAME usb_command_app_tests COMMAND test_usb_command_app)
