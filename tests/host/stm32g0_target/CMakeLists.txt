cmake_minimum_required(VERSION 3.16)
project(ProgMateSTM32G0TargetHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(test_stm32g0_target
    test_stm32g0_target.c
    ../../../Drivers/target/stm32/stm32g0/stm32g0_target.c
    ../../../Drivers/target/stm32/stm32g0/stm32g0_flash.c
    ../../../Drivers/target/target_validation.c
    ../../../Libraries/crc/crc.c
    ../../../Drivers/swd/test/target_image.c
)

target_include_directories(test_stm32g0_target PRIVATE
    ../../../
    ../../../Drivers
    ../../../Libraries
)

target_compile_options(test_stm32g0_target PRIVATE
    -Wall -Wextra -Werror
)

enable_testing()
add_test(NAME stm32g0_target_identity_tests COMMAND test_stm32g0_target)
