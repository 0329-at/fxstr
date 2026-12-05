// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// Compiles with the minimum supported compilers (GCC 13, Clang 19, MSVC 19.27). This is
// the compile check for the alias-template CTAD requirement: the length is deduced, not
// written out. <format> may be missing there, so only the C++20 core is exercised.
#include <fixed_string.hpp>

static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 3);
static_assert(fxstr::version == "1.3.0");

constexpr fxstr::fixed_string small = "abc";
static_assert(small.size() == 3);
static_assert(small.view() == "abc");
static_assert(small + "de" == "abcde");
static_assert(small.substr<1>() == "bc");

constexpr fxstr::fixed_string text = "hello";
static_assert(text.find('l') == 2);
static_assert(text.starts_with("he"));
static_assert(text.ends_with('o'));
static_assert(fxstr::hash{}(text) == fxstr::hash{}("hello"));
static_assert(fxstr::to_fixed<5>("hello") == text);

int main() { return small[0] == 'a' ? 0 : 1; }
