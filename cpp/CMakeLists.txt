# Copyright 2025 NXP
# SPDX-License-Identifier: BSD-3-Clause

# Specify the minimum version for CMake
cmake_minimum_required(VERSION 3.14)

# Define the module name
set(MODULE_NAME "egf_api")

set(CMAKE_CXX_STANDARD 17)
#set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Directories
set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Sources
set(LIB_SOURCES
    ${SRC_DIR}/egf_api.cpp
)

# Library target (static)
add_library(${MODULE_NAME} STATIC
    ${LIB_SOURCES}
)
target_include_directories(${MODULE_NAME} PUBLIC
    ${INCLUDE_DIR}/egf_api
)

target_link_libraries(${MODULE_NAME} PRIVATE pthread rt)

# Set rpath so runtime can find libraries in /usr/local/lib (matches Makefile LDFLAGS)
set_target_properties(${MODULE_NAME} PROPERTIES
    INSTALL_RPATH "/usr/local/lib"
    BUILD_WITH_INSTALL_RPATH TRUE
)

# Export the module to the parent scope
set(${MODULE_NAME}_TARGET ${MODULE_NAME} PARENT_SCOPE)

# Optional install target similar to Makefile
install(TARGETS ${MODULE_NAME}
    ARCHIVE DESTINATION lib
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
)
