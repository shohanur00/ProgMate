cmake_minimum_required(VERSION 3.16)
project(ProgMateCRC32HostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(test_crc32
    test_crc32.c
    ../../../Libraries/crc/crc.c
)

target_include_directories(test_crc32 PRIVATE
    ../../../Libraries/crc
)

enable_testing()
add_test(NAME crc32_incremental_tests COMMAND test_crc32)
