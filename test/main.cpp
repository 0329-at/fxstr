// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// fixed_string 库自检：xmake run fixed_string_test，或 xmake test 都会执行它。
// 编译期能查的都写成 static_assert；运行期行为（swap、at 抛异常、容器、格式化）放在 main。
// 注意：运行期用 check() 而不是 assert()，Release 构建里 NDEBUG 会让 assert 整个消失。
#include <fixed_string.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace {

using fxstr::basic_fixed_string;
using fxstr::fixed_string;

// 不依赖 NDEBUG 的检查
void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "check failed: %s\n", what);
        std::abort();
    }
}

// ---------- 构造 ----------
constexpr auto from_literal = basic_fixed_string{"hello"};  // 字面量推导长度
static_assert(from_literal.size == 5);
static_assert(from_literal.size() == 5);
static_assert(from_literal.length() == 5);
static_assert(from_literal.max_size() == 5);
static_assert(!from_literal.empty);

constexpr fixed_string<0> empty_string = "";
static_assert(empty_string.empty);
static_assert(empty_string.size == 0);

constexpr auto from_chars = basic_fixed_string{'a', 'b', 'c'};  // 逐字符构造
static_assert(from_chars == "abc");

constexpr std::array<char, 3> letters{'x', 'y', 'z'};
constexpr auto from_range = [] {
#if defined(__cpp_lib_containers_ranges)
    return fixed_string<3>(std::from_range, letters);
#else
    return fixed_string<3>(letters.begin(), letters.end());
#endif
}();
static_assert(from_range == "xyz");

constexpr fixed_string<3> from_iterators(letters.begin(), letters.end());
static_assert(from_iterators == "xyz");

constexpr fxstr::fixed_wstring wide = L"hi";
static_assert(wide.size == 2);

// ---------- 元素访问 ----------
static_assert(from_literal[0] == 'h');
static_assert(from_literal.front() == 'h');
static_assert(from_literal.back() == 'o');
static_assert(from_literal.at(1) == 'e');

// ---------- 迭代器与 ranges ----------
static_assert(std::ranges::size(from_literal) == 5);
static_assert(!std::ranges::empty(from_literal));
static_assert(*from_literal.begin() == 'h');
static_assert(*from_literal.rbegin() == 'o');
static_assert(std::string_view(from_literal.begin(), from_literal.end()) == "hello");

// ---------- 拼接（5 种重载） ----------
static_assert((from_literal + from_chars) == "helloabc");
static_assert((from_literal + '!') == "hello!");
static_assert(('!' + from_literal) == "!hello");
static_assert((from_literal + " world") == "hello world");
static_assert(("world " + from_literal) == "world hello");
static_assert((from_literal + from_chars).size == 8);

// ---------- 比较 ----------
static_assert(from_literal == "hello");
static_assert(from_literal != "hellp");
static_assert(from_literal < "hellp");
static_assert(from_literal <= "hello");
static_assert(from_literal > "hella");
static_assert(from_literal >= "hello");
static_assert((from_literal <=> "hello") == 0);
static_assert((from_literal <=> "hellp") < 0);
static_assert(from_literal == fixed_string<5>{"hello"});

// ---------- substr（P3094 之外的扩展） ----------
static_assert(from_literal.substr<1, 3>() == "ell");
static_assert(from_literal.substr<2>() == "llo");
static_assert(from_literal.substr<5>().empty);

// ---------- 隐式转换 ----------
static_assert(std::string_view(from_literal) == "hello");

}  // namespace

int main() {
    fixed_string<5> lhs = "hello";
    fixed_string<5> rhs = "world";

    // 非成员 swap 与成员 swap
    fxstr::swap(lhs, rhs);
    check(lhs == "world" && rhs == "hello", "fxstr::swap");
    lhs.swap(rhs);
    check(lhs == "hello" && rhs == "world", "basic_fixed_string::swap");

    // at 越界抛 out_of_range，合法下标正常返回
    bool threw = false;
    try {
        (void)lhs.at(5);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    check(threw, "at(5) 应当抛 out_of_range");
    check(lhs.at(0) == 'h' && lhs.at(4) == 'o', "at() 合法下标");

    // libstdc++ 的 std::hash<string_view>::operator() 不是 constexpr，只能在运行期比较
    check(std::hash<fixed_string<5>>{}(lhs) == std::hash<std::string_view>{}("hello"), "std::hash");

    // hash + operator== 支持做 unordered_map 的键
    std::unordered_map<fixed_string<5>, int> counts;
    counts[lhs] = 42;
    counts[fixed_string<5>{"hello"}] += 1;
    check(counts.size() == 1, "unordered_map 键");
    check(counts.at("hello") == 43, "unordered_map 值");

    // formatter
    check(std::format("{}", lhs) == "hello", "formatter {}");
    check(std::format("{:>7}|", lhs) == "  hello|", "formatter 右对齐");
    check(std::format("{:<7}|", lhs) == "hello  |", "formatter 左对齐");

    return 0;
}
