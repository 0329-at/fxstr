// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file concat_test.cpp
/// @brief concat() agrees with the operator+ chain and keeps the layout guarantees.
#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <string_view>
#include <type_traits>

namespace {

constexpr fxstr::fixed_string<3> abc = "abc";
constexpr fxstr::fixed_string<2> de = "de";
constexpr fxstr::fixed_string<0> nothing = "";

// Compile-time agreement with the operator+ chain.
static_assert(fxstr::concat(abc, de) == "abcde");
static_assert(fxstr::concat(abc, de).size() == 5);
static_assert(fxstr::concat(abc, de).data()[5] == '\0');
static_assert(fxstr::concat(abc, de) == abc + de);

// Empty parts contribute nothing.
static_assert(fxstr::concat(abc, nothing, de) == "abcde");
static_assert(fxstr::concat(nothing, nothing).size() == 0);

// Single characters and string literals.
static_assert(fxstr::concat(abc, '!', de) == "abc!de");
static_assert(fxstr::concat(abc, "-", de) == "abc-de");
static_assert(fxstr::concat("x", abc) == "xabc");
static_assert(fxstr::concat(abc, "") == "abc");

// Wide characters use the same interface.
constexpr fxstr::fixed_wstring<2> ab = L"ab";
static_assert(fxstr::concat(ab, L"c") == L"abc");

// The other character types do too.
constexpr fxstr::fixed_u16string<2> u16ab = u"ab";
static_assert(fxstr::concat(u16ab, u"c") == u"abc");
constexpr fxstr::fixed_u32string<2> u32ab = U"ab";
static_assert(fxstr::concat(u32ab, U"c") == U"abc");
#if defined(__cpp_char8_t)
constexpr fxstr::fixed_u8string<2> u8ab = u8"ab";
static_assert(fxstr::concat(u8ab, u8"c") == u8"abc");
#endif

// The result keeps the layout guarantees.
static_assert(sizeof(fxstr::concat(abc, de)) == 6);
static_assert(std::is_trivially_copyable_v<decltype(fxstr::concat(abc, de))>);

TEST(Concat, RuntimeOperandsUseTheConstexprOverload) {
    const fxstr::fixed_string<3> left = abc;
    const fxstr::fixed_string<2> right = de;
    const auto joined = fxstr::concat(left, right);
    EXPECT_EQ(joined.view(), "abcde");
    EXPECT_EQ(joined.data()[5], '\0');
}

TEST(Concat, AgreesWithTheOperatorChainAtRuntime) {
    const fxstr::fixed_string<3> left = abc;
    const fxstr::fixed_string<2> right = de;
    const auto chained = left + right;
    const auto joined = fxstr::concat(left, right);
    EXPECT_EQ(joined.view(), chained.view());
}

}  // namespace
