# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2024

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sths34pf80_display_sample)

# Add the module's include directory for custom headers
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../include)

FILE(GLOB app_sources src/*.c)
FILE(GLOB font_sources src/fonts/*.c)
target_sources(app PRIVATE ${app_sources} ${font_sources})