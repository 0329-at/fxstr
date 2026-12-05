# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#requirements)

**English** | [简体中文](README.zh-CN.md)

`fxstr` is a header-only, dependency-free fixed-capacity string for C++20. The length is
part of the type (`fxstr::fixed_string<8>`), so instances can be used as non-type template
parameters and string operations are available in constant expressions. The interface
implements [P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
(`std::basic_fixed_string`) with one extension, `substr<Pos, Count>()`.

```cpp
#include <fixed_string.hpp>

// The address is a template argument, so the check runs during compilation.
template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4() {
    unsigned dots = 0, digits = 0, octet = 0;
    for (char c : Address) {
        if (c == '.') {
            if (digits == 0 || octet > 255) return false;
            octet = 0, digits = 0, ++dots;
        } else if (c >= '0' && c <= '9') {
            if (++digits > 3) return false;
            octet = octet * 10 + static_cast<unsigned>(c - '0');
        } else {
            return false;
        }
    }
    return dots == 3 && digits > 0 && octet <= 255;
}

constexpr fxstr::fixed_string dns = "10.0.0.1";   // fxstr::fixed_string<8>, size deduced
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
```

## Contents

- [Characteristics](#characteristics)
- [Requirements](#requirements)
- [Installation](#installation)
- [Usage](#usage)
- [Configuration](#configuration)
- [Compile-time semantics](#compile-time-semantics)
- [API](#api)
- [Building from source](#building-from-source)
- [Verified configurations](#verified-configurations)
- [Differences from P3094R6](#differences-from-p3094r6)
- [Project layout](#project-layout)
- [License](#license)

## Characteristics

| Property | Value |
| --- | --- |
| Distribution | single header, `#include <fixed_string.hpp>` |
| Dependencies | C++ standard library only |
| Object layout | `N + 1` bytes with a trailing `'\0'`; standard layout and trivially copyable |
| Heap allocation | none |
| Exceptions | not required; `-fno-exceptions` is supported |
| Interface | P3094R6 `std::basic_fixed_string` |


## Requirements

The library is a single header and requires a C++20 compiler (concepts, ranges and
three-way comparison). Minimum versions:

| Compiler | Minimum version | Notes |
| --- | --- | --- |
| GCC | 11.1 | `<format>` from GCC 13, optional |
| Clang | 14.0 | `<format>` requires libc++ 17 or later |
| MSVC | 19.30 (VS 2022 17.0) | build with `/std:c++20` |
| Apple Clang | 15.0 | `<format>` depends on the Xcode SDK |

`<format>` and `std::from_range` are optional. The header detects them with feature-test
macros and only the corresponding extras are unavailable on older standard libraries.
Exceptions are optional as well: the header compiles with `-fno-exceptions` (MSVC
`/EHs-c-`), in which case `at()` terminates instead of throwing.

Size deduction from the initializer (`fxstr::fixed_string s = "abc";`) relies on
alias-template class argument deduction, which GCC 11 and Clang 14 do not implement. The
header still compiles on those compilers; write the size explicitly instead:
`fxstr::fixed_string<3> s = "abc";`.

Building the tests and examples additionally requires [xmake](https://xmake.io) 2.9 or
later. The configure step stops with a diagnostic when the compiler lacks C++20:

```text
error: fxstr requires C++20 or newer (concepts, ranges, three-way comparison)
```

## Installation

### Single header

```bash
git clone https://github.com/0329-at/fxstr.git
cp fxstr/include/fixed_string.hpp your_project/include/
```

### xmake

```lua
add_includedirs("path/to/fxstr/include")
```

An installed prefix can be used in the same way:

```bash
xmake install -y fxstr --installdir=/your/prefix
add_includedirs("/your/prefix/include")
```

### CMake

FetchContent:

```cmake
include(FetchContent)

FetchContent_Declare(
    fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG        v1.2.0)

FetchContent_MakeAvailable(fxstr)

target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

Installed package:

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/your/prefix
cmake --install build
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

The installation also provides `fxstr.pc`:

```bash
g++ -std=c++20 $(pkg-config --cflags fxstr) main.cpp
```

### vcpkg

The repository ships an overlay port, so no registry update is needed:

```bash
git clone https://github.com/0329-at/fxstr.git
vcpkg install fxstr --overlay-ports=./fxstr/ports
```

`find_package(fxstr CONFIG REQUIRED)` then resolves to the installed port.

### Compiler flags

```bash
g++ -std=c++20 -Ipath/to/fxstr/include main.cpp
```

## Usage

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. The size is deduced from the literal: fixed_string<4>.
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. Concatenation keeps the size in the type: fixed_string<11>.
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 3. Substrings are computed at compile time as well.
    static_assert(header.substr<9, 2>() == "OK");

    // 4. Runtime interop: string_view, formatting and hash-based containers.
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<11>, int> counters;
    ++counters[header];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(header));
}
```

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## Configuration

No macro has to be defined. Available options:

| Macro | Default | Effect |
| --- | --- | --- |
| `FXSTR_ASSERT(condition)` | `assert(condition)` | Handler called by debug builds when a precondition fails |
| `FXSTR_NO_CHECKS` | not defined | Removes contract checks; a violation is undefined behaviour |

```cpp
// Release build without contract checks.
#define FXSTR_NO_CHECKS
#include <fixed_string.hpp>
```

```cpp
// Route the debug assertion through an existing handler.
#define FXSTR_ASSERT(c) my_assert(c)
#include <fixed_string.hpp>
```

A precondition violation is a compile error during constant evaluation and terminates at
runtime. Version information is available as macros and as a `std::string_view`:

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 2);
std::cout << fxstr::version;   // "1.2.0"
```

## Compile-time semantics

Literal construction, comparison and concatenation are `consteval`, as specified by
P3094R6: they must be evaluated at compile time. Runtime code copies a compile-time
constant or builds a string from an iterator range.

```cpp
constexpr fxstr::fixed_string method = "GET";    // constant expression
fxstr::fixed_string<3> runtime_method = method;  // copy of a constant

// fxstr::fixed_string<3> bad = "GET";           // error: consteval call at runtime
// runtime_method == "GET"                       // error: consteval comparison at runtime
if (runtime_method.view() == "GET") { /* ... */ } // compare as std::string_view
```

## API

| Category | Members |
| --- | --- |
| Types | `basic_fixed_string<CharT, N>`, `fixed_string<N>`, `fixed_u8string`, `fixed_u16string`, `fixed_u32string`, `fixed_wstring` |
| Construction | character pack (`'a', 'b', 'c'`), string literal (`consteval`), iterator range, range (`std::from_range`), copy |
| Capacity | `size()`, `length()`, `max_size()`, `empty()`; also usable as values, e.g. `decltype(s)::size` |
| Element access | `operator[]`, `at()`, `front()`, `back()` |
| Iteration | `begin()`, `end()`, `cbegin()`, `cend()`, `rbegin()`, `rend()`, `crbegin()`, `crend()` |
| Conversion | `c_str()`, `data()`, `view()`, implicit `operator std::string_view()` |
| Substrings | `substr<Pos, Count = N - Pos>()` (extension) |
| Concatenation | `fixed + fixed`, `fixed + char`, `char + fixed`, `fixed + literal`, `literal + fixed` |
| Comparison | `==`, `!=`, `<`, `<=`, `>`, `>=`, `<=>` against `fixed_string` and string literals |
| Streams | `operator<<` |
| Hashing | `std::hash<basic_fixed_string<...>>` |
| Formatting | `std::formatter<basic_fixed_string<...>>` when `<format>` is available |

### Compile-time properties

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // size is a compile-time constant
static_assert(s.size == 3);            // also usable as a value
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 characters plus the trailing '\0'
```

### Non-type template parameters

```cpp
template <fxstr::fixed_string Command>
constexpr int parse() {
    if constexpr (Command == "start") return 1;
    else if constexpr (Command == "stop") return 2;
    else return 0;
}

static_assert(parse<"start">() == 1);
```

### Runtime construction

```cpp
std::optional<fxstr::fixed_string<4>> to_fixed(std::string_view text) {
    if (text.size() != 4) return std::nullopt;
    return fxstr::fixed_string<4>(text.begin(), text.end());
}
```

## Building from source

```bash
# Configure with an explicit toolchain (gcc, clang, msvc or mingw).
xmake f -c -y --toolchain=gcc

# Self-test and examples are opt-in targets.
xmake build -y fxstr_test example_01_compile_time example_02_runtime example_03_interop
xmake run fxstr_test
xmake run example_01_compile_time

# Or run the test through xmake's test runner.
xmake test -y
```

The CMake build exposes the same examples:

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
```

`xmake project -k compile_commands` regenerates `compile_commands.json` (it is also
refreshed on every build), which provides compile flags for clangd and clice.

## Verified configurations

| CI job | Environment | Coverage |
| --- | --- | --- |
| ubuntu gcc / clang | latest GCC and Clang | build, self-test, examples |
| windows msvc | Visual Studio 2022 | build, self-test, examples |
| macos clang | latest Apple Clang | build, self-test, examples |
| minimum gcc / clang | GCC 11.1, Clang 14 (Ubuntu 22.04) | header compiled with `-Werror` |
| no exceptions | GCC, `-fno-exceptions`, with and without `FXSTR_NO_CHECKS` | self-test |
| sanitizers | GCC with ASan and UBSan | self-test |
| cmake | CMake install, `find_package`, pkg-config | consumer projects |

The minimum-version job compiles the header only, because the self-test and examples use
`std::format`.

## Differences from P3094R6

| Topic | fxstr | P3094R6 |
| --- | --- | --- |
| Literal construction, comparison, concatenation | `consteval` | `consteval` |
| Substrings | `substr<Pos, Count>()` provided | not provided |
| `<format>` support | guarded by a feature-test macro | always available |

`substr` is the only functional extension; the remaining interface follows the proposal.

## Project layout

```text
.
├── include/fixed_string.hpp    # the library (single header)
├── test/main.cpp               # self-test: compile-time and runtime checks
├── examples/                   # example programs
├── ci/                         # header check and consumer projects used by CI
├── cmake/                      # CMake package config and pkg-config templates
├── ports/fxstr/                # vcpkg overlay port
├── CMakeLists.txt              # CMake INTERFACE target for FetchContent users
├── xmake.lua                   # build system: library, tests, examples
├── CHANGELOG.md
├── LICENSE
└── COPYRIGHT
```

## License

MIT. See [LICENSE](LICENSE). Copyright (c) 2026 0329-at.
