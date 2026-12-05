// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file main.cpp
/// @brief 示例：在编译期解析 IPv4 地址，并把结果原样打印出来。
#include <fixed_string.hpp>

#include <cstddef>
#include <format>
#include <print>

namespace {

constexpr bool is_digit(char c) noexcept { return c >= '0' && c <= '9'; }

struct parsed_ipv4 {
    bool valid = false;
    unsigned value = 0;
};

template <fxstr::fixed_string Address>
consteval parsed_ipv4 parse_ipv4() {
    parsed_ipv4 result{};
    std::size_t octets = 0;
    unsigned digits = 0;
    unsigned octet = 0;

    for (std::size_t i = 0; i < Address.size(); ++i) {
        const char c = Address[i];
        if (c == '.') {
            if (digits == 0) {
                return {};
            }
            result.value = (result.value << 8U) | octet;
            octet = 0;
            digits = 0;
            ++octets;
        } else if (is_digit(c)) {
            // 前导零只允许单独出现（"0"），"01" 这种写法算非法。
            if (digits == 0 && c == '0' && i + 1 < Address.size() && is_digit(Address[i + 1])) {
                return {};
            }
            octet = octet * 10U + static_cast<unsigned>(c - '0');
            ++digits;
            if (digits > 3 || octet > 255) {
                return {};
            }
        } else {
            return {};
        }
    }
    if (digits == 0 || octets != 3) {
        return {};
    }
    result.value = (result.value << 8U) | octet;
    result.valid = true;
    return result;
}

constexpr fxstr::fixed_string host = "192.168.1.1";
constexpr fxstr::fixed_string port = "8080";
constexpr auto endpoint = host + ":" + port;

static_assert(parse_ipv4<host>().valid);
static_assert(parse_ipv4<host>().value == 0xC0A80101U);
static_assert(!parse_ipv4<port>().valid);
static_assert(!parse_ipv4<"256.0.0.1">().valid);
static_assert(!parse_ipv4<"192.168.1">().valid);
static_assert(!parse_ipv4<"192.168.01.1">().valid);
static_assert(endpoint == "192.168.1.1:8080");
static_assert(endpoint.size() == host.size() + 1 + port.size());

}  // namespace

int main() {
    static constexpr auto endpoint_view = endpoint.view();

    std::println("{} | {} 个字符 | host=0x{:08X}", endpoint, endpoint.size(),
                 parse_ipv4<host>().value);
    std::println("host={} port={} view={} ({} 字节)", host.view(), port.view(), endpoint_view,
                 endpoint_view.size());
}
