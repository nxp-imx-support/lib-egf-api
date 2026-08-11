# Copyright 2025 NXP
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.14)

project(egf_api_example_basic LANGUAGES CXX)

set(EXAMPLE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

set(EXAMPLE_SOURCES ${EXAMPLE_DIR}/main.cpp)

add_executable(egf_api_example_basic ${EXAMPLE_SOURCES})

# Add the "egf_api" library
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../.. ${CMAKE_BINARY_DIR}/egf_api)

# Add compiler options
target_compile_options(egf_api_example_basic PRIVATE -Wall -Wextra -O2)

# Link the target with libraries
target_link_libraries(egf_api_example_basic PRIVATE egf_api pthread rt)
