// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file 02_http_request.cpp
/// @brief Parses an HTTP request line during constant evaluation and rejects
///        malformed requests with static_assert.

#include <fixed_string.hpp>

#include <cstddef>
#include <fmt/format.h>

namespace http {

/// Splits "METHOD /path HTTP/x.y" into its three fields and validates the request.
template <fxstr::fixed_string Request>
struct request_line {
    static constexpr std::size_t npos = fxstr::fixed_string<0>::npos;

    static constexpr std::size_t method_end = Request.find(' ');
    static constexpr std::size_t path_end =
        method_end == npos ? npos : Request.find(' ', method_end + 1);

    static constexpr auto verb = Request.template substr<0, method_end == npos ? 0 : method_end>();
    static constexpr auto path = Request.template substr<
        method_end == npos ? 0 : method_end + 1,
        (method_end == npos || path_end == npos) ? 0 : path_end - method_end - 1>();
    static constexpr auto version = Request.template substr<path_end == npos ? 0 : path_end + 1>();

    static constexpr bool valid =
        method_end != npos && path_end != npos && path.starts_with('/') &&
        (verb == "GET" || verb == "POST" || verb == "PUT" || verb == "DELETE") &&
        (version == "HTTP/1.1" || version == "HTTP/2");
};

using get_user = request_line<"GET /users/42 HTTP/1.1">;
using create_order = request_line<"POST /orders HTTP/2">;

static_assert(get_user::valid);
static_assert(get_user::verb == "GET");
static_assert(get_user::path == "/users/42");
static_assert(get_user::version == "HTTP/1.1");

static_assert(create_order::valid);
static_assert(create_order::verb == "POST");
static_assert(create_order::path == "/orders");

static_assert(!request_line<"GET /users/42">::valid);          // missing version
static_assert(!request_line<"FETCH /users HTTP/1.1">::valid);  // unsupported method
static_assert(!request_line<"GET users HTTP/1.1">::valid);     // path without a leading '/'
static_assert(!request_line<"POST /orders HTTP/1.0">::valid);  // unsupported version

}  // namespace http

int main() {
    fmt::println("{:<8}{:<14}{}", "VERB", "PATH", "VERSION");
    fmt::println("{:<8}{:<14}{}", http::get_user::verb.view(), http::get_user::path.view(),
                 http::get_user::version.view());
    fmt::println("{:<8}{:<14}{}", http::create_order::verb.view(), http::create_order::path.view(),
                 http::create_order::version.view());
}
