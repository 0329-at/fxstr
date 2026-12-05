// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 03_interop.cpp
/// @brief 与标准库互操作：std::string / std::string_view / ranges 算法 / 迭代器。

#include <fixed_string.hpp>

#include <algorithm>
#include <iostream>
#include <ranges>
#include <string>
#include <string_view>

int main() {
    constexpr fxstr::fixed_string greeting = "hello, world";

    // 1) 转成 std::string_view 与 std::string。
    std::string_view view = greeting;
    std::string owned(view);

    // 2) 定长字符串是 range，可以直接喂给 <ranges> 算法。
    const auto comma = std::ranges::find(greeting, ',');
    const auto prefix_end =
        static_cast<std::size_t>(std::ranges::distance(greeting.begin(), comma));
    std::cout << "first half: " << std::string_view(greeting.data(), prefix_end) << '\n';

    // 3) 反向迭代器同样可用。
    std::string reversed(greeting.rbegin(), greeting.rend());
    std::cout << "reversed  : " << reversed << '\n';

    // 4) std::string 再转回定长字符串（长度必须匹配）。
    constexpr std::size_t length = 5;
    if (owned.size() >= length) {
        const fxstr::fixed_string<length> head(owned.begin(), owned.begin() + length);
        if (head == "hello") {
            std::cout << "head      : " << head << " (matched)\n";
        }
    }
}
