# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Copyright (c) 2026 0329-at
cmake_minimum_required(VERSION 3.20)
project(fxstr_consumer LANGUAGES CXX)

# Consumes an installed fxstr through its package config, exactly as a user would.
find_package(fxstr 1.0 CONFIG REQUIRED)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE fxstr::fxstr)
