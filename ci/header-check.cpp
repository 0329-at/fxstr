// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// Compiles with the minimum supported compilers, where <format> is not available yet
// and alias-template CTAD (deducing N) is not implemented either. Only the header and
// its C++20 core are exercised here; the sizes are therefore written explicitly.
#include <fixed_string.hpp>

static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 2);
static_assert(fxstr::version == "1.2.0");

constexpr fxstr::fixed_string<3> small = "abc";
static_assert(small.size() == 3);
static_assert(small.view() == "abc");
static_assert(small + "de" == "abcde");
static_assert(small.substr<1>() == "bc");

int main() {
    return small[0] == 'a' ? 0 : 1;
}
