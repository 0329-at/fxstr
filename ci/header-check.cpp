// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// Compiles with the minimum supported compilers (GCC 13, Clang 19, MSVC 19.27). This is
// the compile check for the alias-template CTAD requirement: the length is deduced, not
// written out. <format> may be missing there, so only the C++20 core is exercised.
#include <fixed_string.hpp>

constexpr fxstr::fixed_string small = "abc";
static_assert(small.size() == 3);
static_assert(small.view() == "abc");
static_assert(small + "de" == "abcde");
static_assert(small.substr<1>() == "bc");

constexpr fxstr::fixed_string text = "hello";
static_assert(text.find('l') == 2);
static_assert(text.starts_with("he"));
static_assert(text.ends_with('o'));

static_assert(fxstr::concat(small, "de") == "abcde");
static_assert(fxstr::concat(small, small, small).size() == 9);
static_assert(fxstr::concat(small, '!').size() == 4);

constexpr fxstr::fixed_u16string<2> u16 = u"ab";
static_assert(fxstr::concat(u16, u"c") == u"abc");
constexpr fxstr::fixed_u32string<2> u32 = U"ab";
static_assert(fxstr::concat(u32, U"c") == U"abc");
#if defined(__cpp_char8_t)
constexpr fxstr::fixed_u8string<2> u8 = u8"ab";
static_assert(fxstr::concat(u8, u8"c") == u8"abc");
#endif

int main() { return small[0] == 'a' ? 0 : 1; }
