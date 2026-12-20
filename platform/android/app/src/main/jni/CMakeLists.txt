# OpenSoundCtl - open source Bluetooth audio peripheral control.
# Copyright (C) 2026 OpenSoundCtl contributors
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22.1)
project(opensoundctl_jni LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(OPENSOUNDCTL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../..")

add_library(opensoundctl_jni SHARED
  jni_bridge.cpp
  ${OPENSOUNDCTL_ROOT}/core/src/gaia_frame.cpp
  ${OPENSOUNDCTL_ROOT}/core/src/gaia_client.cpp
  ${OPENSOUNDCTL_ROOT}/core/src/json.cpp
  ${OPENSOUNDCTL_ROOT}/core/src/registry.cpp
  ${OPENSOUNDCTL_ROOT}/core/src/session.cpp
)
target_include_directories(opensoundctl_jni PRIVATE
  ${OPENSOUNDCTL_ROOT}/core/include
  ${OPENSOUNDCTL_ROOT}/core/src
)
target_compile_options(opensoundctl_jni PRIVATE -Wall -Wextra -Wpedantic)

find_library(android_log log)
target_link_libraries(opensoundctl_jni ${android_log})
