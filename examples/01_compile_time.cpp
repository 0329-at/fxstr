// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 01_compile_time.cpp
/// @brief 编译期用法：长度由字面量推导，拼接、比较、取子串全部在常量求值中完成。

#include <fixed_string.hpp>

#include <print>

// 1) 字符串长度是类型的一部分，可以直接作为非类型模板参数。
template <fxstr::fixed_string Name, int Id>
struct event {
    static constexpr auto name = Name;
    static constexpr int id = Id;
};

using boot = event<"boot", 1>;
using shutdown = event<"shutdown", 2>;

static_assert(boot::id < shutdown::id);
static_assert(boot::name != shutdown::name);

int main() {
    // 2) 什么都不用写，长度自动推导。
    constexpr fxstr::fixed_string greeting = "hello";
    static_assert(greeting.size() == 5);

    // 3) 拼接结果的长度同样是推导出来的。
    constexpr auto message = greeting + ", fixed_string!";
    static_assert(message.size() == 20);
    static_assert(message == "hello, fixed_string!");

    // 4) 子串也发生在编译期。
    constexpr auto who = message.substr<7, 12>();
    static_assert(who == "fixed_string");

    // 5) 直接交给 std::println，formatter 特化已经准备好了。
    std::println("message = {}", message);
    std::println("who     = {}", who);
    std::println("event   = {} #{}", boot::name, boot::id);
}
