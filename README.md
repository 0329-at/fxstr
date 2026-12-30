<!-- SPDX-License-Identifier: LicenseRef-MITNC-1.1 -->
<!-- Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE -->
<!-- Copyright (c) 2026 0329-at -->
# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MITNC-1.1](https://img.shields.io/badge/License-MITNC--1.1-red.svg)](LICENSE)

**English** | [简体中文](README.zh-CN.md)

`fxstr` is a header-only C++20 library for fixed-size strings. The length is part of the type, so a string can be passed as a non-type template parameter and checked, concatenated, or searched at compile time, while the same type still works at run time. It uses only the standard library and needs no separate build step.

## Features

- **Length in the type**: `fxstr::fixed_string<6>` is a string whose length is fixed at 6.
- **Compile-time and run-time use**: literals can be processed at compile time; values can also be built from iterators or characters at run time.
- **The usual string operations**: comparison, concatenation, slicing, searching, hashing, formatting, and stream output.
- **Five character types**: `char`, `wchar_t`, `char8_t`, `char16_t`, and `char32_t`.
- **Easy to integrate**: use the header directly, or consume it through CMake or xmake.

## Requirements

- C++20, with class template argument deduction for alias templates (P1814R0) so that `fxstr::fixed_string s = "abc";` works.
- Minimum compiler versions: GCC 13.1, Clang 19.1, MSVC 19.27, and Apple Clang 17.0.
- `std::format` support is optional. If `<format>` is unavailable, everything else still works.

## Installation and integration

### Use the header directly

Add `include/fixed_string.hpp` to your project and put its directory on the include path:

```cpp
#include <fixed_string.hpp>
```

The license requires the full terms and notices to travel with redistributed copies, so ship `LICENSE` and `COPYRIGHT` together with the header.

### CMake

With `FetchContent`:

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.2.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

If you already have the source tree, call `add_subdirectory(path/to/fxstr)` instead and link the same `fxstr::fxstr` target.

To install first and consume the package later:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build --prefix path/to/prefix
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(app PRIVATE fxstr::fxstr)
```

The installation also provides `fxstr.pc`; use `pkg-config --cflags fxstr` to get the include path.

### xmake

Point xmake at the header directory:

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

## Quick start

```cpp
#include <fixed_string.hpp>

#include <string>
#include <string_view>

// A compile-time string can be used as a template argument.
constexpr fxstr::fixed_string greeting = "hello";
static_assert(greeting == "hello");
static_assert(greeting.size() == 5);

// Use consteval to check a string at compile time.
template <fxstr::fixed_string Path>
consteval bool is_api_path() {
    return Path.starts_with("/api/");
}
static_assert(is_api_path<"/api/users">());

int main() {
    const std::string input = "world";
    const fxstr::fixed_string<5> name(input.begin(), input.end());
    const std::string_view view = name;  // implicit conversion
    return view == "world" ? 0 : 1;
}
```

## Typical use cases

### Unit symbols

Put the unit symbol into the type so that a misspelled symbol fails to compile:

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
static_assert(kilometre::scale == 1000);
```

### Compile-time HTTP request-line parsing

Combine `find`, `substr`, and `starts_with` to validate a request line at compile time:

```cpp
#include <cstddef>
#include <fixed_string.hpp>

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
static_assert(get_user::valid);
static_assert(get_user::verb == "GET");
static_assert(get_user::path == "/users/42");
static_assert(get_user::version == "HTTP/1.1");

static_assert(!request_line<"GET /users/42">::valid);          // missing version
static_assert(!request_line<"FETCH /users HTTP/1.1">::valid);  // unsupported method
static_assert(!request_line<"GET users HTTP/1.1">::valid);     // path does not start with '/'
static_assert(!request_line<"POST /orders HTTP/1.0">::valid);  // unsupported version
```

Inside a dependent template, call the member template as `Request.template substr<...>()`.

### Runtime command dispatch

Commands read at run time can go straight into an unordered table keyed by fixed-length strings:

```cpp
#include <fixed_string.hpp>

#include <iostream>
#include <iterator>
#include <string_view>
#include <unordered_map>

using command = fxstr::fixed_string<4>;

constexpr command ping = "PING";
constexpr command size = "SIZE";
constexpr command quit = "QUIT";

struct route {
    std::string_view action;
    int status;
};

const std::unordered_map<command, route> routes{
    {ping, {"reply with pong", 200}},
    {size, {"report the payload size", 200}},
    {quit, {"close the session", 204}},
};

void dispatch(std::istream& input) {
    const command verb{std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>()};
    if (const auto it = routes.find(verb); it != routes.end()) {
        std::cout << it->second.action << '\n';
    }
}
```

See `examples/` for complete programs.

## Everyday operations

### Construction and substrings

```cpp
constexpr fxstr::fixed_string<5> a = "hello";
constexpr fxstr::fixed_string<3> b{'a', 'b', 'c'};

std::string source = "world";
fxstr::fixed_string<5> c(source.begin(), source.end());

constexpr auto part = a.substr<1, 3>();  // "ell"
static_assert(part == "ell");
```

The length must match the template argument. Strings of different lengths are different types: a `fixed_string<5>` is not a `fixed_string<4>`. Use `substr` to cut a shorter string, or construct the target length directly.

### Size and access

```cpp
constexpr fxstr::fixed_string word = "word";
static_assert(word.size() == 4);
static_assert(!word.empty());
static_assert(word[0] == 'w');
static_assert(word.front() == 'w');
static_assert(word.back() == 'd');
static_assert(word.view() == "word");
```

`size()`, `length()`, and `max_size()` return the fixed length, and `empty()` reports whether it is zero. `data()` and `c_str()` return a pointer to a NUL-terminated buffer, while `view()` returns a `std::basic_string_view`; the type also converts implicitly to `std::string_view`. `at()` throws `std::out_of_range` on an invalid index, or terminates the process when exceptions are disabled.

### Concatenation

```cpp
constexpr auto request = fxstr::concat("GET", " ", "/index");
static_assert(request == "GET /index");

constexpr fxstr::fixed_string<5> left = "hello";
constexpr fxstr::fixed_string<1> right = "!";
static_assert(left + right == "hello!");
static_assert(left + "!" == "hello!");
```

`concat` joins any number of strings, character arrays, and single characters in one call. If any argument is a character array, the call must be a constant expression.

### Searching and comparison

```cpp
constexpr fxstr::fixed_string path = "/api/users/42";
static_assert(path.starts_with("/api/"));
static_assert(path.contains("users"));
static_assert(path.find("/users") == 4);
static_assert(path.ends_with("42"));

constexpr fxstr::fixed_string<3> abc = "abc";
constexpr fxstr::fixed_string<4> abcd = "abcd";
static_assert(abc < abcd);
static_assert(abc == "abc");
```

`rfind()`, `compare()`, `starts_with()`, `ends_with()`, and `contains()` are available as well. Strings compare by value, with the same operators and result kinds as `std::string_view`.

### Hashing, formatting, and output

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <unordered_map>

constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;
counts[name] = 1;

std::cout << name << '\n';                 // direct output
std::cout << std::format("{:>8}", name) << '\n';  // "   fxstr"
```

`std::hash` is compatible with the matching `std::string_view` specialization, so a `fixed_string` works directly as an unordered-container key. `std::format` is available only when the standard library provides `<format>`. With the fmt library, pass `.view()`, for example `fmt::format("{}", name.view())`.

### Other character types

The aliases `fixed_wstring`, `fixed_u8string`, `fixed_u16string`, and `fixed_u32string` mirror `fixed_string`:

```cpp
constexpr fxstr::fixed_wstring wide = L"wide";
static_assert(wide == L"wide");
```

## Common questions

**Why doesn't `fxstr::fixed_string<3> a = "abcd";` compile?**

The length is part of the type, so the literal must have exactly that length. Use `<4>`, or take a substring of a longer string.

**Why can't a run-time string be compared or concatenated with a literal?**

Following P3094R6, every constructor, comparison, and concatenation overload that takes a character array (including `concat`) is `consteval`; there is no run-time counterpart for literals. Two run-time objects can still be compared or concatenated; alternatively, call `view()` before comparing with a literal.

```cpp
fxstr::fixed_string<3> word = "abc";
// word == "abc";          // error: word is not a constant expression
if (word.view() == "abc") { /* ... */ }  // OK
```

**Why does `fxstr::fixed_string{'a', 'b', 'c'}` fail to deduce on MSVC?**

MSVC does not currently deduce the length from the per-character form. Write `fxstr::fixed_string<3>{'a', 'b', 'c'}` instead. Literal initialization and iterator construction are unaffected.

**How do I turn off precondition checks?**

Defining `FXSTR_NO_CHECKS` compiles the checks out; a violated precondition then has undefined behaviour. `FXSTR_ASSERT` can replace the default assertion handler. Use the same `FXSTR_*` settings throughout the project. The bounds handling in `at()` is not affected by `FXSTR_NO_CHECKS`.

**Why can't I construct a string with `std::from_range`?**

This release targets C++20 and does not provide the C++23 `std::from_range` constructor. For run-time input, construct from an iterator range instead.

## Building and testing from source

CMake builds the library, tests, and examples. Tests and examples are off by default when fxstr is added as a subdirectory.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

With xmake:

```bash
xmake f -y -m release
xmake build -y fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake test -y
```

Pass `-DFXSTR_BUILD_TESTS=OFF` or `-DFXSTR_BUILD_EXAMPLES=OFF` to skip either part.

## License

fxstr is released under the [MIT + No Capture License 1.1 (MITNC-1.1)](LICENSE). It is a source-available license, not an OSI-approved open-source license. Commercial use, modification, and redistribution are permitted for everyone other than the "Excluded Parties" defined in the license. The full terms in [LICENSE](LICENSE) govern.

When redistributing the code, keep `LICENSE`, `COPYRIGHT`, and the copyright and `Rights-Reserved` notices in the source files.
