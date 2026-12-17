// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 01_unit_symbols.cpp
/// @brief Compile-time unit symbols: the symbol string is a non-type template
///        parameter, so a wrong symbol cannot compile.

#include <fixed_string.hpp>

#include <fmt/format.h>
#include <iostream>

namespace units {

/// A unit is identified by its symbol and its scale relative to the base unit.
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using metre = unit<"m", 1>;
using kilometre = unit<"km", 1'000>;
using second = unit<"s", 1>;
using hour = unit<"h", 3'600>;

/// A derived unit builds its symbol by concatenating the operand symbols.
template <typename Num, typename Den>
struct ratio {
    static constexpr auto symbol = Num::symbol + "/" + Den::symbol;
    static constexpr int scale = Num::scale / Den::scale;
};

static_assert(metre::symbol == "m");
static_assert(kilometre::scale == 1'000);
static_assert(ratio<metre, second>::symbol == "m/s");
static_assert(ratio<hour, second>::scale == 3'600);

}  // namespace units

int main() {
    using speed = units::ratio<units::metre, units::second>;

    std::cout << fmt::format("{:<14}{}\n", "base unit:   ", units::metre::symbol.view());
    std::cout << fmt::format("{:<14}{} (x{})\n", "scaled unit: ", units::kilometre::symbol.view(),
                             units::kilometre::scale);
    std::cout << fmt::format("{:<14}{} (x{})\n", "derived unit:", speed::symbol.view(),
                             speed::scale);
}
