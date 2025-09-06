# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2024

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sths34pf80_sample)

# Add the module's include directory for custom headers
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../include)

FILE(GLOB app_sources src/*.c)
target_sources(app PRIVATE ${app_sources})