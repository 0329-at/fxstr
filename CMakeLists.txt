# SPDX-License-Identifier: LicenseRef-MITNC-1.1
# Copyright (c) 2026 0329-at
# fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
cmake_minimum_required(VERSION 3.20)
project(fxstr VERSION 1.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

add_library(fxstr INTERFACE)
add_library(fxstr::fxstr ALIAS fxstr)
target_include_directories(fxstr INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(fxstr INTERFACE cxx_std_20)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(FXSTR_IS_TOP_LEVEL ON)
else()
    set(FXSTR_IS_TOP_LEVEL OFF)
endif()

# Tests and examples are opt-in when fxstr is pulled into another project, and on by
# default when it is the top-level project.
option(FXSTR_BUILD_TESTS "Build the GoogleTest suite" ${FXSTR_IS_TOP_LEVEL})
option(FXSTR_BUILD_EXAMPLES "Build the fxstr examples" ${FXSTR_IS_TOP_LEVEL})

# The tests and the examples print through fmt, and the tests use GoogleTest. A package
# found on the system is used when there is one; otherwise the pinned release is fetched
# with FetchContent. fmt::println needs fmt 10 or newer.
if(FXSTR_BUILD_TESTS OR FXSTR_BUILD_EXAMPLES)
    if(NOT TARGET fmt::fmt)
        find_package(fmt 10 CONFIG QUIET)
    endif()
    if(NOT TARGET fmt::fmt)
        include(FetchContent)
        set(FMT_INSTALL OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(fmt
            GIT_REPOSITORY https://github.com/fmtlib/fmt.git
            GIT_TAG 12.2.1
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(fmt)
    endif()
endif()

if(FXSTR_BUILD_TESTS)
    enable_testing()

    if(NOT TARGET GTest::gtest)
        find_package(GTest CONFIG QUIET)
    endif()
    if(NOT TARGET GTest::gtest)
        include(FetchContent)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.17.0
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(googletest)
    endif()

    add_executable(fxstr_test
        test/main.cpp
        test/access_test.cpp
        test/concat_test.cpp
        test/construction_test.cpp
        test/interop_test.cpp
        test/search_test.cpp
        test/search_differential_test.cpp
        test/spec_test.cpp)
    target_link_libraries(fxstr_test PRIVATE fxstr::fxstr GTest::gtest fmt::fmt)
    add_test(NAME fxstr_test COMMAND fxstr_test)

    # Every snippet in test/negative/ is a misuse the library has to reject; that project
    # only configures when all of them fail to compile.
    add_test(NAME fxstr_negative_compile_tests
        COMMAND ${CMAKE_COMMAND}
            -G "${CMAKE_GENERATOR}"
            -S "${CMAKE_CURRENT_SOURCE_DIR}/test/negative"
            -B "${CMAKE_CURRENT_BINARY_DIR}/negative"
            "-DFXSTR_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include")
endif()

if(FXSTR_BUILD_EXAMPLES)
    foreach(name 01_unit_symbols 02_http_request 03_runtime_dispatch)
        add_executable(example_${name} examples/${name}.cpp)
        target_link_libraries(example_${name} PRIVATE fxstr::fxstr fmt::fmt)
    endforeach()
endif()

# Installation is skipped when the project is used through add_subdirectory/FetchContent,
# so the consumer's install tree stays untouched.
if(FXSTR_IS_TOP_LEVEL)
    include(CMakePackageConfigHelpers)

    install(TARGETS fxstr EXPORT fxstrTargets)
    install(FILES include/fixed_string.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(FILES LICENSE COPYRIGHT DESTINATION ${CMAKE_INSTALL_DATADIR}/fxstr)

    install(EXPORT fxstrTargets
        NAMESPACE fxstr::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fxstr)

    configure_package_config_file(
        cmake/fxstrConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/fxstrConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fxstr)
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/fxstrConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion)
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/fxstrConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/fxstrConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fxstr)

    configure_file(cmake/fxstr.pc.in ${CMAKE_CURRENT_BINARY_DIR}/fxstr.pc @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/fxstr.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()
