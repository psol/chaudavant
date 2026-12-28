# SPDX-License-Identifier: MPL-2.0
#
# Tests sur l'hôte, sans ESP-IDF ni matériel :
#
#   cmake -S test/host -B build-host
#   cmake --build build-host
#   ctest --test-dir build-host --output-on-failure
cmake_minimum_required(VERSION 3.16)
project(chaudavant_host_tests C)

enable_testing()

add_executable(test_slots test_slots.c)
target_compile_options(test_slots PRIVATE -Wall -Wextra -Werror)
add_test(NAME test_slots COMMAND test_slots)
