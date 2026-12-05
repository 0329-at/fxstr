// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 01_compile_time.cpp
/// @brief Compile-time usage: sizes are deduced from literals; concatenation,
///        comparison and substring all happen during constant evaluation.

#include <fixed_string.hpp>

#include <format>
#include <iostream>

// 1) The size is part of the type, so the string can be a non-type template parameter.
template <fxstr::fixed_string Name, int Id>
struct event {
    static constexpr auto name = Name;
    static constexpr int id = Id;
};

using boot = event<"boot", 1>;
using shutdown = event<"shutdown", 2>;

static_assert(boot::id < shutdown::id);
static_assert(boot::name != shutdown::name);

int main() {
    // 2) Nothing to spell out: the size is deduced.
    constexpr fxstr::fixed_string greeting = "hello";
    static_assert(greeting.size() == 5);

    // 3) The result size of a concatenation is deduced as well.
    constexpr auto message = greeting + ", fixed_string!";
    static_assert(message.size() == 20);
    static_assert(message == "hello, fixed_string!");

    // 4) Substrings are also computed at compile time.
    constexpr auto who = message.substr<7, 12>();
    static_assert(who == "fixed_string");

    // 5) Printable through std::format (the formatter specialization is built in).
    std::cout << std::format("message = {}\n", message);
    std::cout << std::format("who     = {}\n", who);
    std::cout << std::format("event   = {} #{}\n", boot::name, boot::id);
}
