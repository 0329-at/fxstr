// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 01_compile_time.cpp
/// @brief Compile-time usage: sizes are deduced from literals; concatenation,
///        comparison and substring all happen during constant evaluation.

#include <fixed_string.hpp>

#include <format>
#include <iostream>

// A command table whose command names are part of the type: a typo becomes a
// compile error, not a runtime lookup failure.
template <fxstr::fixed_string Command>
consteval int exit_code() {
    if constexpr (Command == "build") {
        return 0;
    } else if constexpr (Command == "test") {
        return 1;
    } else if constexpr (Command == "clean") {
        return 2;
    } else {
        static_assert(Command.size() == 0, "unknown command");
        return 127;
    }
}

static_assert(exit_code<"build">() == 0);
static_assert(exit_code<"test">() == 1);
static_assert(exit_code<"clean">() == 2);

// The command type carries its name as a non-type template parameter.
template <fxstr::fixed_string Command>
struct subcommand {
    static constexpr auto name = Command;
};

static_assert(subcommand<"build">::name == "build");

int main() {
    // 1) Nothing to spell out: the size is deduced from the initializer.
    constexpr fxstr::fixed_string tool = "fxstr";
    static_assert(tool.size() == 5);

    // 2) The result size of a concatenation is deduced as well.
    constexpr auto banner = tool + " v1.5";
    static_assert(banner.size() == 10);
    static_assert(banner == "fxstr v1.5");

    // 3) Substrings are computed at compile time too.
    constexpr auto version = banner.substr<6, 4>();
    static_assert(version == "v1.5");

    // 4) Sized literals inside the type: the command name is checked while compiling.
    std::cout << std::format("banner  = {}\n", banner);
    std::cout << std::format("version = {}\n", version);
    std::cout << std::format("build   -> exit code {}\n", exit_code<"build">());
    std::cout << std::format("test    -> exit code {}\n", exit_code<"test">());
}
