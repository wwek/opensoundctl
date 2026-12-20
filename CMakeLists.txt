# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(opensoundctl VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_library(opensoundctl_core STATIC
  core/src/gaia_frame.cpp
  core/src/gaia_client.cpp
  core/src/json.cpp
  core/src/registry.cpp
  core/src/session.cpp
)
target_include_directories(opensoundctl_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core/include>
  $<INSTALL_INTERFACE:include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/core/src
)
target_compile_definitions(opensoundctl_core PUBLIC
  OPENSOUNDCTL_PROFILE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/profiles"
)
target_compile_options(opensoundctl_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(osctl platform/cli/main.cpp platform/cli/rfcomm_transport.cpp)
target_link_libraries(osctl PRIVATE opensoundctl_core)
target_compile_options(osctl PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
set(OPENSOUNDCTL_TESTS
  test_frame
  test_commands
  test_profile
  test_session_mock
)
foreach(test_name IN LISTS OPENSOUNDCTL_TESTS)
  add_executable(${test_name} tests/${test_name}.cpp)
  target_link_libraries(${test_name} PRIVATE opensoundctl_core)
  target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
