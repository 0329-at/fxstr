# SPDX-License-Identifier: LicenseRef-MITNC-1.1
# Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
# Copyright (c) 2026 0329-at
# fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
cmake_minimum_required(VERSION 3.20)
project(fxstr VERSION 1.2.0 LANGUAGES CXX)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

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
            URL https://github.com/fmtlib/fmt/archive/208219daff58f2a7438f6931cc2ddc358acf33ef.tar.gz
            URL_HASH SHA256=c1106d5352f722a9ed1a822ec64d8ac6513db865bd218cb5e89a6a560c35a3b6)  # v12.2.1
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
            URL https://github.com/google/googletest/archive/52eb8108c5bdec04579160ae17225d66034bd723.tar.gz
            URL_HASH SHA256=745c55415660044610f7fcd3af7a6420d5de16a7dbb9ebfe2e131275676232be)  # v1.17.0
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

    # Contract violations abort, so run them in a child process instead of inside GoogleTest.
    add_executable(fxstr_contract_test test/contract_abort.cpp)
    target_link_libraries(fxstr_contract_test PRIVATE fxstr::fxstr)
    add_test(NAME fxstr_contract_abort_too_many
        COMMAND ${CMAKE_COMMAND}
            "-DTEST_EXECUTABLE=$<TARGET_FILE:fxstr_contract_test>"
            "-DTEST_ARGS=abcd"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/test/expect_abort.cmake")
    add_test(NAME fxstr_contract_abort_too_few
        COMMAND ${CMAKE_COMMAND}
            "-DTEST_EXECUTABLE=$<TARGET_FILE:fxstr_contract_test>"
            "-DTEST_ARGS=ab"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/test/expect_abort.cmake")

    # Every snippet in test/negative/ is a misuse the library has to reject; that project
    # only configures when all of them fail to compile.
    # Configure the negative project with the same compiler and options as this build.
    set(FXSTR_NEGATIVE_CONFIGURE_ARGS
        -G "${CMAKE_GENERATOR}"
        -S "${CMAKE_CURRENT_SOURCE_DIR}/test/negative"
        -B "${CMAKE_CURRENT_BINARY_DIR}/negative"
        "-DFXSTR_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include"
        "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}")
    if(CMAKE_GENERATOR_PLATFORM)
        list(APPEND FXSTR_NEGATIVE_CONFIGURE_ARGS -A "${CMAKE_GENERATOR_PLATFORM}")
    endif()
    if(CMAKE_GENERATOR_TOOLCHAIN)
        list(APPEND FXSTR_NEGATIVE_CONFIGURE_ARGS -T "${CMAKE_GENERATOR_TOOLCHAIN}")
    endif()
    add_test(NAME fxstr_negative_compile_tests
        COMMAND ${CMAKE_COMMAND} ${FXSTR_NEGATIVE_CONFIGURE_ARGS})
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

    # Derive the pkg-config prefix from the installed .pc location so it also works
    # for multiarch libdirs such as lib/x86_64-linux-gnu.
    set(FXSTR_PC_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/pkgconfig")
    if(IS_ABSOLUTE "${FXSTR_PC_INSTALL_DIR}")
        set(FXSTR_PC_INSTALL_DIR_FULL "${FXSTR_PC_INSTALL_DIR}")
    else()
        set(FXSTR_PC_INSTALL_DIR_FULL "${CMAKE_INSTALL_PREFIX}/${FXSTR_PC_INSTALL_DIR}")
    endif()
    file(RELATIVE_PATH FXSTR_PC_PREFIX_RELATIVE
        "${FXSTR_PC_INSTALL_DIR_FULL}" "${CMAKE_INSTALL_PREFIX}")
    configure_file(cmake/fxstr.pc.in ${CMAKE_CURRENT_BINARY_DIR}/fxstr.pc @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/fxstr.pc
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
endif()
