# fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
cmake_minimum_required(VERSION 3.20)
project(fxstr VERSION 1.1.0 LANGUAGES CXX)

add_library(fxstr INTERFACE)
add_library(fxstr::fxstr ALIAS fxstr)
target_include_directories(fxstr INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(fxstr INTERFACE cxx_std_20)

include(GNUInstallDirs)
install(TARGETS fxstr EXPORT fxstrTargets)
install(FILES include/fixed_string.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT fxstrTargets
    NAMESPACE fxstr::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/fxstr)
install(FILES LICENSE COPYRIGHT DESTINATION ${CMAKE_INSTALL_DATADIR}/fxstr)

# Opt-in demo and examples, mirroring the xmake targets.
option(FXSTR_BUILD_EXAMPLES "Build the fxstr demo and examples" OFF)
if (FXSTR_BUILD_EXAMPLES)
    add_executable(fxstr_demo src/main.cpp)
    target_link_libraries(fxstr_demo PRIVATE fxstr::fxstr)

    foreach(name 01_compile_time 02_runtime 03_interop)
        add_executable(example_${name} examples/${name}.cpp)
        target_link_libraries(example_${name} PRIVATE fxstr::fxstr)
    endforeach()
endif()
