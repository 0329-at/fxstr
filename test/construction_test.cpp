// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file construction_test.cpp
/// @brief Constructors, deduction guides and the version macros.

#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <array>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using fxstr::fixed_string;

static_assert(FXSTR_VERSION_MAJOR == 1);
static_assert(FXSTR_VERSION_MINOR == 0);
static_assert(FXSTR_VERSION_PATCH == 0);
static_assert(fxstr::version == "1.0.0");

// The length is deduced from the initializer (alias-template CTAD, P1814R0).
constexpr fixed_string literal = "abc";
static_assert(literal.size == 3);
static_assert(literal.view() == "abc");

// Character pack. MSVC 19.27 accepts alias-template CTAD from a literal but not
// from a character pack, so the length is explicit there.
#if defined(_MSC_VER)
constexpr fixed_string<3> packed{'a', 'b', 'c'};
#else
constexpr fixed_string packed{'a', 'b', 'c'};
#endif
static_assert(packed == literal);

// Empty string.
constexpr fixed_string empty = "";
static_assert(empty.empty);
static_assert(empty.size == 0);

TEST(Construction, FromLiteral) {
    constexpr fixed_string text = "fixed";
    EXPECT_EQ(text.size(), 5u);
    EXPECT_STREQ(text.c_str(), "fixed");
}

TEST(Construction, FromCharacterPack) {
#if defined(_MSC_VER)
    constexpr fixed_string<2> text{'o', 'k'};
#else
    constexpr fixed_string text{'o', 'k'};
#endif
    EXPECT_EQ(text.view(), "ok");
}

TEST(Construction, FromIteratorPair) {
    const std::string source = "iterator";
    const fixed_string<8> text(source.begin(), source.end());
    EXPECT_EQ(text.view(), "iterator");
}

// The constructor checks the length while copying, so single-pass iterators work.
TEST(Construction, FromSinglePassInputIterators) {
    std::istringstream stream{"stream"};
    const fixed_string<6> text{std::istreambuf_iterator<char>(stream),
                               std::istreambuf_iterator<char>()};
    EXPECT_EQ(text.view(), "stream");
}

TEST(Construction, FromCStringView) {
    const std::string_view source = "view";
    const fixed_string<4> text(source.begin(), source.end());
    EXPECT_EQ(text.view(), "view");
}

TEST(Construction, Copy) {
    constexpr fixed_string<3> source = "abc";
    const fixed_string<3> copy = source;
    EXPECT_EQ(copy, source);
}

#if defined(__cpp_lib_containers_ranges)
TEST(Construction, FromRange) {
    const std::array<char, 3> characters{'x', 'y', 'z'};
    const fixed_string<3> text(std::from_range, characters);
    EXPECT_EQ(text.view(), "xyz");
}
#endif

TEST(Construction, WideCharacters) {
    constexpr fxstr::fixed_wstring text = L"wide";
    static_assert(text.size == 4);
    EXPECT_EQ(text.view(), L"wide");
}

}  // namespace
