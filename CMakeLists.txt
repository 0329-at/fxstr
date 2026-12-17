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

# Opt-in examples, mirroring the xmake targets. They format their output with fmt, so they
# do not depend on the standard library shipping <format>.
option(FXSTR_BUILD_EXAMPLES "Build the fxstr examples (requires fmt)" OFF)
if(FXSTR_BUILD_EXAMPLES)
    find_package(fmt CONFIG REQUIRED)
    foreach(name 01_unit_symbols 02_http_request 03_runtime_dispatch)
        add_executable(example_${name} examples/${name}.cpp)
        target_link_libraries(example_${name} PRIVATE fxstr::fxstr fmt::fmt)
    endforeach()
endif()

# Installation is skipped when the project is used through add_subdirectory/FetchContent,
# so the consumer's install tree stays untouched.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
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
