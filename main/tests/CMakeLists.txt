# Host-side unit tests for the hardware-independent modules in ../src.
# This is a standalone project, separate from the Pico firmware build:
#
#   cmake -S tests -B build-tests && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure

cmake_minimum_required(VERSION 3.13)
project(han_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(HAN_TESTS_SANITIZE "Build tests with AddressSanitizer and UBSan" ON)

set(SRC_DIR ${CMAKE_CURRENT_LIST_DIR}/../src)

enable_testing()

function(han_add_test name)
    add_executable(${name} ${name}.c ${ARGN})
    target_include_directories(${name} PRIVATE ${SRC_DIR} ${CMAKE_CURRENT_LIST_DIR})
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    if (HAN_TESTS_SANITIZE)
        target_compile_options(${name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${name} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

han_add_test(test_han_json ${SRC_DIR}/han_json.c)
han_add_test(test_han_framer ${SRC_DIR}/han_framer.c)
han_add_test(test_byte_ring)
han_add_test(test_wifi_monitor ${SRC_DIR}/wifi_monitor.c)
han_add_test(test_status_led ${SRC_DIR}/status_led.c)
