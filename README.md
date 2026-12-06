# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**English** | [简体中文](README.zh-CN.md)

A fixed-capacity string for C++20 that fits in one header and uses only the standard
library. The capacity is part of the type, so a string can be passed as a non-type template
parameter and validated while the program is compiled.

```cpp
#include <fixed_string.hpp>

template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4()
{
    std::size_t parts = 0;
    std::size_t digits = 0;
    unsigned value = 0;

    for (char c : Address.view()) {
        if (c == '.') {
            if (digits == 0 || value > 255) return false;
            ++parts;
            digits = 0;
            value = 0;
        } else if (c >= '0' && c <= '9') {
            if (digits == 3) return false;                  // more than three digits
            if (digits != 0 && value == 0) return false;    // leading zero
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++digits;
        } else {
            return false;
        }
    }
    return parts == 3 && digits != 0 && value <= 255;
}

constexpr auto dns = "10.0.0.1";
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
static_assert(!is_valid_ipv4<"192.168.01.1">());
```

## Contents

- [Requirements](#requirements)
- [Installation](#installation)
- [Usage](#usage)
- [API](#api)
- [Configuration](#configuration)
- [Compile-time semantics](#compile-time-semantics)
- [Building from source](#building-from-source)
- [Tests](#tests)
- [Differences from P3094R6](#differences-from-p3094r6)
- [Project layout](#project-layout)
- [License](#license)

## Requirements

The length is deduced from the initializer (`fxstr::fixed_string s = "abc";`), which
requires class template argument deduction for alias templates (P1814R0). The first
releases that implement it are the minimum:

| Compiler  | Minimum version   |
| --------- | ----------------- |
| GCC       | 13.1              |
| Clang     | 19.1              |
| MSVC      | 19.27 (VS 2019 16.7) |
| Apple Clang | 17.0 (Xcode 16.3) |

`std::format` support is optional. It is used when the standard library provides
`<format>` (GCC 13, libc++ 17, MSVC 19.30); without it, the formatting specialization is
simply not declared.

MSVC 19.27 deduces the length from a string literal but not from a character pack
(`fixed_string{'a', 'b'}`); pass the length explicitly there. Everywhere else the
deduction works as written in the quick start.

The configure step runs a small probe and stops with a readable message when the compiler
is older than the table above.

## Installation

### Copy the header

```cpp
// Add path/to/fxstr/include to the include path, then:
#include <fixed_string.hpp>
```

### xmake

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

### CMake

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

Installed package:

```cmake
find_package(fxstr 1.0 CONFIG REQUIRED)
target_link_libraries(app PRIVATE fxstr::fxstr)
```

### vcpkg (overlay port)

```bash
vcpkg install fxstr --overlay-ports=ports
```

### pkg-config

```bash
c++ -std=c++20 app.cpp $(pkg-config --cflags fxstr)
```

## Usage

The type is immutable: its size is fixed, its bytes are the characters plus a terminating
`'\0'`, and every copy is independent.

```cpp
constexpr fxstr::fixed_string method = "GET";
constexpr fxstr::fixed_string path = "/users/42";
constexpr auto request_line = method + ' ' + path;
static_assert(request_line == "GET /users/42");
```

Any `fixed_string` can be used as a non-type template parameter:

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
```

Strings built at runtime use the iterator-pair or character-pack constructors, because the
literal constructor is `consteval`:

```cpp
std::string_view input = "runtime";
fxstr::fixed_string<7> text(input.begin(), input.end());
```

Searching and slicing work like `std::string_view`:

```cpp
constexpr fxstr::fixed_string url = "https://example.com/index.html";

static_assert(url.starts_with("https://"));
static_assert(url.ends_with(".html"));
static_assert(url.find("example") == 8);
static_assert(url.substr<8, 7>() == "example");
```

Formatting uses the `std::string_view` formatter, so width and alignment work as usual:

```cpp
std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
```

## API

| Group        | Members |
| ------------ | ------- |
| Types        | `basic_fixed_string<CharT, N>`, `fixed_string<N>`, `fixed_u8string<N>`, `fixed_u16string<N>`, `fixed_u32string<N>`, `fixed_wstring<N>` |
| Construction | character pack, `consteval` literal, iterator pair, `std::from_range`, copy |
| Capacity     | `size`, `length`, `max_size` (integral constants), `empty` |
| Elements     | `operator[]`, `at`, `front`, `back`, `data`, `c_str` |
| Iterators    | `begin`, `end`, `cbegin`, `cend`, `rbegin`, `rend`, `crbegin`, `crend` |
| Operations   | `substr<Pos, Count>`, `swap` |
| Searching    | `starts_with`, `ends_with`, `contains`, `find`, `rfind`, `compare`, `npos` |
| Conversions  | `view`, implicit `std::basic_string_view` |
| Comparison   | `==`, `<=>` between strings; `consteval` `==`, `<=>` with literals |
| Hashing      | `std::hash` specialization |
| Formatting   | `std::formatter` specialization, `operator<<` |

`substr` and the searching helpers are extensions. Everything else follows the interface
in P3094R6.

## Configuration

| Macro             | Default | Effect |
| ----------------- | ------- | ------ |
| `FXSTR_ASSERT`    | `assert` | Called when a runtime precondition fails. |
| `FXSTR_NO_CHECKS` | not defined | Removes the checks entirely; a violated precondition becomes undefined behaviour. |

Exceptions are not required. `at` throws `std::out_of_range` when exceptions are enabled
and calls `std::abort()` otherwise. Precondition violations are compile errors during
constant evaluation and terminate the process at runtime.

The version is available to the preprocessor and as a constant:

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1);
static_assert(FXSTR_VERSION_MINOR == 0);
static_assert(fxstr::version == "1.0.0");
```

## Compile-time semantics

Following P3094R6, the literal constructor and the operators taking string literals are
`consteval`. A `fixed_string` therefore cannot be built from a literal at runtime:

```cpp
fxstr::fixed_string<3> a{"abc"};              // error: consteval call at runtime
fxstr::fixed_string<3> b("abc");              // error: no matching constructor
fxstr::fixed_string<3> c(std::string_view{"abc"}.begin(), ...);  // ok: iterator pair
```

The same applies to comparisons and concatenation with literals; compare through `view()`
or against another `constexpr` string at runtime.

## Building from source

```bash
xmake f -y                        # Windows without MSVC: xmake f -p mingw -y
xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake run example_02_http_request
xmake test
```

The examples are also buildable with CMake:

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
./build/example_01_unit_symbols
```

## Tests

The test suite uses GoogleTest, which xmake installs automatically:

```bash
xmake test
xmake run fxstr_test --gtest_filter='Search.*'
```

| File | Covers |
| ---- | ------ |
| `test/construction_test.cpp` | constructors, deduction guides, version macros |
| `test/access_test.cpp` | capacity, element access, iterators, substrings |
| `test/search_test.cpp` | `starts_with`, `ends_with`, `contains`, `find`, `rfind`, `compare` |
| `test/interop_test.cpp` | concatenation, comparison, swap, hashing, formatting |

## Differences from P3094R6

| Feature | fxstr | P3094R6 |
| ------- | ----- | ------- |
| `substr<Pos, Count>` | provided | not provided |
| Searching helpers | provided | not provided |

Literal construction, comparison and concatenation are `consteval` in both, and both
require alias-template CTAD.

## Project layout

```
include/fixed_string.hpp   the library
test/                      GoogleTest suite
examples/                  unit symbols, HTTP request line, runtime dispatch
ci/                        compile checks and the CMake consumer
cmake/                     package configuration and pkg-config template
ports/fxstr/               vcpkg overlay port
```

## License

MIT. See [LICENSE](LICENSE).
