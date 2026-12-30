// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file access_test.cpp
/// @brief Capacity, element access, iterators and substrings.

#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <type_traits>

namespace {

using fxstr::fixed_string;

constexpr fixed_string text = "hello";

// The capacity is part of the type.
static_assert(text.size == 5);
static_assert(text.length == 5);
static_assert(text.max_size == 5);
static_assert(!text.empty);
static_assert(sizeof(text) == 6);

// The type is usable as a non-type template parameter.
template <fixed_string Name>
struct component {
    static constexpr auto name = Name;
};
using cpu = component<"cpu">;
static_assert(cpu::name == "cpu");

// Standard-layout and trivially copyable, as required for a structural type.
static_assert(std::is_standard_layout_v<fixed_string<5>>);
static_assert(std::is_trivially_copyable_v<fixed_string<5>>);

TEST(Access, Subscript) {
    constexpr fixed_string word = "word";
    EXPECT_EQ(word[0], 'w');
    EXPECT_EQ(word[3], 'd');
}

#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
TEST(Access, AtReportsOutOfRange) {
    constexpr fixed_string word = "word";
    EXPECT_EQ(word.at(1), 'o');
    EXPECT_THROW(static_cast<void>(word.at(4)), std::out_of_range);
}
#else
TEST(Access, AtReportsOutOfRange) { GTEST_SKIP() << "built without exception support"; }
#endif

TEST(Access, FrontAndBack) {
    constexpr fixed_string word = "word";
    EXPECT_EQ(word.front(), 'w');
    EXPECT_EQ(word.back(), 'd');
}

TEST(Access, Iterators) {
    constexpr fixed_string word = "word";
    EXPECT_EQ(std::string(word.begin(), word.end()), "word");
    EXPECT_EQ(std::string(word.cbegin(), word.cend()), "word");
    EXPECT_EQ(std::string(word.rbegin(), word.rend()), "drow");
    EXPECT_EQ(std::string(word.crbegin(), word.crend()), "drow");

    std::string collected;
    for (char character : word) {
        collected.push_back(character);
    }
    EXPECT_EQ(collected, "word");
}

TEST(Access, DataAndView) {
    constexpr fixed_string word = "word";
    EXPECT_EQ(word.data(), word.view().data());
    EXPECT_STREQ(word.c_str(), "word");
    EXPECT_EQ(word.view(), "word");
}

TEST(Access, StringViewConversion) {
    constexpr fixed_string word = "word";
    const std::string_view view = word;
    EXPECT_EQ(view, "word");
    EXPECT_EQ(view.size(), 4u);
}

TEST(Access, Substring) {
    constexpr fixed_string word = "hello world";

    constexpr auto prefix = word.substr<0, 5>();
    constexpr auto suffix = word.substr<6>();
    constexpr auto middle = word.substr<3, 5>();
    constexpr auto empty = word.substr<5, 0>();

    static_assert(prefix == "hello");
    static_assert(suffix == "world");
    static_assert(middle == "lo wo");
    static_assert(empty == "");
    static_assert(prefix.size == 5);

    EXPECT_EQ(prefix.view(), "hello");
    EXPECT_EQ(suffix.view(), "world");
}

}  // namespace
