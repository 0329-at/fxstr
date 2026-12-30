// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file interop_test.cpp
/// @brief Concatenation, comparisons, swap, hashing and formatting.

#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <fmt/format.h>

#include <functional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <version>

#if defined(__cpp_lib_format)
#include <format>
#endif

namespace {

using fxstr::fixed_string;

// ---------- Concatenation ----------
constexpr fixed_string lhs = "abc";
constexpr fixed_string rhs = "de";

static_assert((lhs + rhs) == "abcde");
static_assert((lhs + rhs).size == 5);
static_assert((lhs + '!') == "abc!");
static_assert(('!' + lhs) == "!abc");
static_assert((lhs + "de") == "abcde");
static_assert(("ab" + lhs) == "ababc");

TEST(Interop, Concatenation) {
    constexpr fixed_string first = "GET ";
    constexpr fixed_string second = "/index";
    EXPECT_EQ((first + second).view(), "GET /index");
    EXPECT_EQ((first + '?').view(), "GET ?");
}

// ---------- Comparisons ----------
constexpr fixed_string short_word = "abc";
constexpr fixed_string long_word = "abcd";

static_assert(short_word == short_word);
static_assert(short_word != long_word);
static_assert(short_word < long_word);
static_assert(long_word > short_word);
static_assert(short_word == "abc");
static_assert(short_word != "abd");
static_assert((short_word <=> "abc") == 0);
static_assert((short_word <=> "abd") < 0);

TEST(Interop, Comparison) {
    constexpr fixed_string expected = "abc";
    EXPECT_EQ(short_word, expected);
    EXPECT_LT(short_word, long_word);
}

// ---------- swap ----------
TEST(Interop, Swap) {
    fixed_string<3> first = "abc";
    fixed_string<3> second = "xyz";

    first.swap(second);
    EXPECT_EQ(first.view(), "xyz");
    EXPECT_EQ(second.view(), "abc");

    fxstr::swap(first, second);
    EXPECT_EQ(first.view(), "abc");
    EXPECT_EQ(second.view(), "xyz");
}

// ---------- Hash ----------
TEST(Interop, HashMatchesStringView) {
    constexpr fixed_string word = "hash";
    using hasher = std::hash<fixed_string<4>>;

    EXPECT_EQ(hasher{}(word), std::hash<std::string_view>{}(word.view()));
    EXPECT_EQ(hasher{}(word), hasher{}(fixed_string<4>("hash")));
}

// ---------- Formatting ----------
TEST(Interop, StreamOutput) {
    constexpr fixed_string word = "stream";
    std::ostringstream out;
    out << word;
    EXPECT_EQ(out.str(), "stream");
}

// An embedded '\0' is an ordinary character: the length, not the first terminator, ends the
// string. Output through operator<< must print every character, as the proposal requires.
TEST(Interop, EmbeddedNullCharacters) {
    constexpr fixed_string<3> with_nul = "a\0b";
    static_assert(with_nul.size == 3);
    static_assert(with_nul.find('\0') == 1);
    static_assert(with_nul.starts_with('a'));
    static_assert(with_nul.ends_with('b'));
    static_assert(with_nul == "a\0b");
    static_assert((with_nul + "c").view() == std::string_view("a\0bc", 4));
    static_assert(fxstr::concat(with_nul, "c").view() == std::string_view("a\0bc", 4));

    const std::string expected("a\0b", 3);
    EXPECT_EQ(with_nul.view(), std::string_view(expected));
    EXPECT_EQ(std::hash<fixed_string<3>>{}(with_nul),
              std::hash<std::string_view>{}(std::string_view(expected)));

    std::ostringstream out;
    out << with_nul;
    EXPECT_EQ(out.str(), expected);

#if defined(__cpp_lib_format)
    EXPECT_EQ(std::format("{}", with_nul), expected);
    EXPECT_EQ(std::format("{:>5}", with_nul), "  " + expected);
#endif
    EXPECT_EQ(fmt::format("{}", with_nul.view()), expected);
}

#if defined(__cpp_lib_format)
TEST(Interop, Formatting) {
    constexpr fixed_string word = "fmt";

    EXPECT_EQ(std::format("{}", word), "fmt");
    EXPECT_EQ(std::format("{:>6}", word), "   fmt");
    EXPECT_EQ(std::format("{:*^7}", word), "**fmt**");
}
#endif

// fmt is the formatting library the examples use, so it must work with the implicit
// conversion to std::string_view even when the standard library has no <format>.
TEST(Interop, FmtFormatting) {
    constexpr fixed_string word = "fmt";

    EXPECT_EQ(fmt::format("{}", word.view()), "fmt");
    EXPECT_EQ(fmt::format("{:>6}", word.view()), "   fmt");
    EXPECT_EQ(fmt::format("{:*^7}", word.view()), "**fmt**");
}

// ---------- Structural type ----------
template <fixed_string Name, int Id>
struct board {};

using cpu = board<"cpu", 1>;
using gpu = board<"gpu", 2>;

static_assert(!std::is_same_v<cpu, gpu>);
static_assert(std::is_same_v<cpu, board<"cpu", 1>>);

}  // namespace
