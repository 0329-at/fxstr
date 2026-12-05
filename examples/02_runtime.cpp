// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 02_runtime.cpp
/// @brief Runtime usage: turn a std::string_view into a fixed_string, then use it
///        with std::format and std::unordered_map.

#include <fixed_string.hpp>

#include <cstddef>
#include <format>
#include <iostream>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace {

/// Copy a runtime string_view into a fixed-size string.
/// The size is fixed at compile time, so a mismatch is reported to the caller.
template <std::size_t N>
std::optional<fxstr::fixed_string<N>> to_fixed(std::string_view text) {
    if (text.size() != N) {
        return std::nullopt;
    }
    return fxstr::fixed_string<N>(text.begin(), text.end());
}

}  // namespace

int main() {
    constexpr std::string_view input = "GET";
    if (const auto method = to_fixed<3>(input)) {
        std::cout << std::format("{:<8}|{:>8}\n", *method, "method");
    }

    // Fixed-size strings work as unordered_map keys.
    std::unordered_map<fxstr::fixed_string<4>, int> counters;
    counters[fxstr::fixed_string<4>("GET ")];
    ++counters[fxstr::fixed_string<4>("POST")];

    // The conversion to std::string_view is implicit.
    std::string_view view = fxstr::fixed_string<4>("POST");
    std::cout << "view = " << view << '\n';

    const auto too_long = to_fixed<2>("GET");
    std::cout << "to_fixed<2>(\"GET\") = " << (too_long ? "ok" : "rejected") << '\n';
}
