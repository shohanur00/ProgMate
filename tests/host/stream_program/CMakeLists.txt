cmake_minimum_required(VERSION 3.16)
project(ProgMateStreamingProgramHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(test_stream_program
    test_stream_program.c
    ../../../Drivers/swd/program/swd_program.c
    ../../../Drivers/target/target_validation.c
    ../../../Drivers/target/package/target_package_reader.c
    ../../../Drivers/storage/storage.c
    ../../../Drivers/storage/ram/storage_ram.c
    ../../../Libraries/crc/crc.c
)

target_include_directories(test_stream_program PRIVATE
    ../../../Drivers
    ../../../Libraries
)

enable_testing()
add_test(NAME streaming_program_tests COMMAND test_stream_program)
