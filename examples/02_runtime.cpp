// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
/// @file 02_runtime.cpp
/// @brief Runtime usage: values built from std::string_view, the searching helpers and
///        fixed_string as an unordered_map key.

#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    constexpr std::string_view request = "GET /index.html HTTP/1.1";

    // Runtime construction goes through the iterator constructor; the capacity is part of
    // the type, so the caller slices the view to the exact size instead of relying on
    // silent truncation.
    const fxstr::fixed_string<3> method(request.begin(), request.begin() + 3);
    const fxstr::fixed_string<8> version(request.end() - 8, request.end());

    std::cout << std::format("method  = {:<6} ({})\n", method, method.size());
    std::cout << std::format("version = {:<6} ({})\n", version, version.size());

    // The searching helpers mirror std::string_view and stay constexpr.
    constexpr fxstr::fixed_string path = "/index.html";
    static_assert(path.starts_with('/'));
    static_assert(path.ends_with(".html"));
    static_assert(path.find('.') == 6);
    static_assert(path.rfind('.') == 6);
    static_assert(path.contains("index"));

    std::cout << "path    = " << path << '\n';
    std::cout << "target  = " << request.substr(request.find(' ') + 1) << '\n';

    // A runtime-built value works as a map key as well.
    std::unordered_map<fxstr::fixed_string<3>, int> status;
    status[method] = 200;
    std::cout << std::format("status  = {}\n", status.at(method));
}
