// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 03_interop.cpp
/// @brief Interoperability with the standard library: std::string, std::string_view,
///        <ranges> algorithms and iterators.

#include <fixed_string.hpp>

#include <algorithm>
#include <iostream>
#include <ranges>
#include <string>
#include <string_view>

int main() {
    // The length is deduced from the literal (alias template CTAD).
    const fxstr::fixed_string greeting = "hello, world";

    // 1) Converting to std::string_view and std::string.
    std::string_view view = greeting;
    std::string owned(view);

    // 2) A fixed_string is a range, so <ranges> algorithms accept it directly.
    const auto comma = std::ranges::find(greeting, ',');
    const auto prefix_end =
        static_cast<std::size_t>(std::ranges::distance(greeting.begin(), comma));
    std::cout << "first half: " << std::string_view(greeting.data(), prefix_end) << '\n';

    // 3) Reverse iterators work as well.
    std::string reversed(greeting.rbegin(), greeting.rend());
    std::cout << "reversed  : " << reversed << '\n';

    // 4) A std::string can be copied back into a fixed_string of matching size.
    constexpr std::size_t length = 5;
    if (owned.starts_with("hello")) {
        const fxstr::fixed_string<length> head(owned.begin(),
                                               owned.begin() + static_cast<std::ptrdiff_t>(length));
        if (head.starts_with("hel")) {
            std::cout << "head      : " << head << " (matched)\n";
        }
    }
}
