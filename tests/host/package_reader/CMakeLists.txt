cmake_minimum_required(VERSION 3.16)
project(ProgMatePackageReaderHostTests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(test_package_reader
    test_package_reader.c
    ../../../Drivers/storage/storage.c
    ../../../Drivers/target/package/target_package_reader.c
    ../../../Libraries/crc/crc.c
)

target_include_directories(test_package_reader PRIVATE
    ../../../
    ../../../Drivers
    ../../../Libraries
)

enable_testing()
add_test(NAME package_reader_tests COMMAND test_package_reader)
