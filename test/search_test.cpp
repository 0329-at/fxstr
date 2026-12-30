// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file search_test.cpp
/// @brief Searching helpers: starts_with, ends_with, contains, find, rfind, compare.

#include <fixed_string.hpp>

#include <gtest/gtest.h>

namespace {

using fxstr::fixed_string;

constexpr fixed_string url = "https://example.com/index.html";
constexpr auto npos = fixed_string<0>::npos;

static_assert(url.starts_with("https://"));
static_assert(url.starts_with('h'));
static_assert(!url.starts_with("http://"));
static_assert(url.ends_with(".html"));
static_assert(url.ends_with('l'));
static_assert(!url.ends_with(".htm"));

static_assert(url.contains("example"));
static_assert(url.contains('.'));
static_assert(!url.contains("ftp"));

static_assert(url.find("com") == 16);
static_assert(url.find('.') == 15);
static_assert(url.find("com", 17) == npos);
static_assert(url.find("nope") == npos);

static_assert(url.rfind('.') == 25);
static_assert(url.rfind('.', 20) == 15);
static_assert(url.rfind("com") == 16);
static_assert(url.rfind("nope") == npos);

static_assert(url.compare("https://example.com/index.html") == 0);
static_assert(url.compare("https://example.com/index.htm") > 0);
static_assert(url.compare("z") < 0);

constexpr fixed_string nothing = "";
static_assert(nothing.empty);
static_assert(nothing.find("x") == npos);
static_assert(nothing.starts_with(""));
static_assert(nothing.ends_with(""));

TEST(Search, PrefixAndSuffix) {
    constexpr fixed_string path = "/var/log/app.log";
    EXPECT_TRUE(path.starts_with("/var"));
    EXPECT_TRUE(path.ends_with(".log"));
    EXPECT_FALSE(path.contains("tmp"));
}

TEST(Search, FindPositions) {
    constexpr fixed_string csv = "one,two,three";
    EXPECT_EQ(csv.find(','), 3u);
    EXPECT_EQ(csv.find(',', 4), 7u);
    EXPECT_EQ(csv.rfind(','), 7u);
    EXPECT_EQ(csv.find("two"), 4u);
    EXPECT_EQ(csv.find("four"), npos);
}

TEST(Search, Compare) {
    constexpr fixed_string a = "alpha";
    constexpr fixed_string b = "beta";
    EXPECT_EQ(a.compare(a), 0);
    EXPECT_LT(a.compare(b), 0);
    EXPECT_GT(b.compare(a), 0);
}

}  // namespace
