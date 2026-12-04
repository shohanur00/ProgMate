cmake_minimum_required(VERSION 3.16)
project(ProgMateStorageHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(test_storage
    test_storage.c
    ../../../Drivers/storage/storage.c
    ../../../Drivers/storage/ram/storage_ram.c
)

enable_testing()
add_test(NAME storage_tests COMMAND test_storage)
