// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 02_runtime.cpp
/// @brief 运行期用法：把用户输入解析成 fixed_string，配合 std::format、std::unordered_map。

#include <fixed_string.hpp>

#include <cstddef>
#include <format>
#include <iostream>
#include <optional>
#include <string_view>
#include <unordered_map>

namespace {

/// 把运行期的 string_view 复制进定长字符串。
/// 长度在编译期确定，因此必须显式检查：超长返回 std::nullopt 这类错误由调用方处理。
template <std::size_t N>
std::optional<fxstr::fixed_string<N>> to_fixed(std::string_view text) {
    if (text.size() != N) {
        return std::nullopt;
    }
    return fxstr::fixed_string<N>(text.begin(), text.end());
}

}  // namespace

int main() {
    constexpr std::string_view input = "GET";
    if (const auto method = to_fixed<3>(input)) {
        std::cout << std::format("{:<8}|{:>8}\n", *method, "method");
    }

    // 长度由模板参数给出，仍可当作 unordered_map 的键。
    std::unordered_map<fxstr::fixed_string<4>, int> counters;
    counters[fxstr::fixed_string<4>("GET ")];
    ++counters[fxstr::fixed_string<4>("POST")];

    // 与 string_view 之间是隐式转换，不需要手动调用 view()。
    std::string_view view = fxstr::fixed_string<4>("POST");
    std::cout << "view = " << view << '\n';

    const auto too_long = to_fixed<2>("GET");
    std::cout << "to_fixed<2>(\"GET\") = " << (too_long ? "ok" : "rejected") << '\n';
}
