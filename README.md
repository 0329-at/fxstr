# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%2B-blue.svg)](#requirements)

**English** | [简体中文](README.zh-CN.md)

`fxstr` is a zero-dependency, header-only **fixed-capacity string** for C++20 and newer.
The length is part of the type, so a string can be used as a non-type template
parameter, and construction, concatenation, comparison and substring all work during
constant evaluation. The interface follows
[P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
(`std::basic_fixed_string`).

```cpp
#include <fixed_string.hpp>

// The address is part of the type: the whole check is evaluated at compile time.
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

constexpr fxstr::fixed_string dns = "10.0.0.1";   // fxstr::fixed_string<8>: size deduced
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
```

A typo in a protocol string, an IP address or a command name becomes a compile error,
without any runtime parser.

## Why fxstr

- **Zero dependencies** — one header, standard library only.
- **Type-level length** — the size is deduced from the initializer; the type is structural,
  so it works directly as a template parameter.
- **Constant expression first** — literal construction, comparison and concatenation are
  `consteval`, exactly as P3094R6 specifies.
- **Always NUL-terminated** — `data()[size()]` is `'\0'`, so `c_str()` is safe.
- **No heap allocation** — characters live inside the object
  (`sizeof(fixed_string<N>) == N + 1`, `std::is_trivially_copyable_v`).
- **Standard interop** — implicit `std::string_view`, `std::hash`, `std::formatter`,
  iterators, ranges, stream output.
- **Free choice of runtime facilities** — compiles with `-fno-exceptions`, and contract
  checks can be disabled for release or embedded builds.

## Requirements

The library itself is a single header and needs **C++20** (concepts, ranges,
`<=>`). These are the minimum compiler versions:

| Compiler | Minimum version | Notes |
| --- | --- | --- |
| GCC | **11.1** | `<format>` from GCC 13 (optional; the header works without it) |
| Clang | **14.0** | `<format>` needs libc++ 17 or newer |
| MSVC | **19.30** (VS 2022 17.0) | build with `/std:c++20` |
| Apple Clang | **15.0** | `<format>` support depends on the Xcode SDK |

`<format>` and `std::from_range` are optional: the header detects them through
feature-test macros and only those extras are dropped on older standard libraries.
Exceptions are optional too: the header compiles with `-fno-exceptions` (MSVC
`/EHs-c-`), in which case `at()` terminates instead of throwing.

Deducing `N` from the initializer (`fxstr::fixed_string s = "abc";`) relies on
alias-template class argument deduction, which GCC 11 and Clang 14 do not implement.
The header itself still builds there; write the size explicitly instead:
`fxstr::fixed_string<3> s = "abc";`.

To build the demo, tests and examples you also need [xmake](https://xmake.io) ≥ 2.9.
The configure step fails with a readable message when the compiler lacks C++20:

```text
error: fxstr requires C++20 or newer (concepts, ranges, three-way comparison)
```

## Configuration

Contract checking and version reporting are configurable with a few macros; none of
them has to be defined.

| Macro | Default | Effect |
| --- | --- | --- |
| `FXSTR_ASSERT(condition)` | `assert(condition)` | Handler used by debug builds when a precondition fails |
| `FXSTR_NO_CHECKS` | not defined | Compiles contract checks out entirely; a violation is undefined behaviour |

```cpp
// Option 1: remove the checks from a release build.
#define FXSTR_NO_CHECKS
#include <fixed_string.hpp>

// Option 2: route the debug assertion through your own handler.
#define FXSTR_ASSERT(c) my_assert(c)
#include <fixed_string.hpp>
```

A precondition violation is a compile error during constant evaluation and terminates
at runtime. With exceptions disabled the header still compiles: `at()` aborts instead
of throwing `std::out_of_range`.

Version information is available both as macros and as a `std::string_view`:

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 2);
std::cout << fxstr::version;   // "1.2.0"
```

## Consteval semantics

Literal construction, comparison and concatenation are `consteval` (P3094R6): they must
be evaluated at compile time. Runtime code copies a compile-time constant, or builds a
string from an iterator range.

```cpp
constexpr fxstr::fixed_string method = "GET";   // ok: constant expression
fxstr::fixed_string<3> runtime_method = method; // ok: copy of a constant

// fxstr::fixed_string<3> bad = "GET";          // error: consteval call at runtime
// runtime_method == "GET"                      // error: consteval comparison at runtime
if (runtime_method.view() == "GET") { /* ... */ } // ok: compare as std::string_view
```

## Quick start

Copy `include/fixed_string.hpp` into your project (or add `include/` to the include
path) and include it:

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. The size is deduced from the literal.
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. Concatenation keeps the size in the type: fixed_string<11>.
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 3. Substrings are computed at compile time as well.
    static_assert(header.substr<9, 2>() == "OK");

    // 4. Runtime interop: string_view, format and unordered_map keys.
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<11>, int> counters;
    ++counters[header];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(header));
}
```

Output:

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## Installation

### Copy the header

```bash
git clone https://github.com/0329-at/fxstr.git
cp fxstr/include/fixed_string.hpp your_project/include/
```

### xmake

```lua
add_includedirs("path/to/fxstr/include")
-- or, when the checkout is a subdirectory:
add_includedirs("third_party/fxstr/include")
```

The project can also be installed into a prefix and consumed from there:

```bash
xmake install -y fxstr --installdir=/your/prefix
# adds -I/your/prefix/include to the consumer
```

### CMake (FetchContent)

```cmake
include(FetchContent)

FetchContent_Declare(
    fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG        v1.2.0)

FetchContent_MakeAvailable(fxstr)

target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

### CMake (installed package)

Installing the project also installs a relocatable CMake package (`fxstrConfig.cmake`,
version file and a `fxstr.pc` for pkg-config):

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/your/prefix
cmake --install build
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

```bash
# pkg-config users
g++ -std=c++20 $(pkg-config --cflags fxstr) main.cpp
```

### vcpkg (overlay port)

The repository ships the port itself, so it can be used without waiting for a
vcpkg registry update:

```bash
git clone https://github.com/0329-at/fxstr.git
vcpkg install fxstr --overlay-ports=./fxstr/ports
```

Then `find_package(fxstr CONFIG REQUIRED)` works as usual.

### Plain compiler flags

```bash
g++ -std=c++20 -Ipath/to/fxstr/include main.cpp
```

## API overview

| Category | Members |
| --- | --- |
| Types | `basic_fixed_string<CharT, N>`, `fixed_string<N>`, `fixed_u8string`, `fixed_u16string`, `fixed_u32string`, `fixed_wstring` |
| Construction | from characters (`'a', 'b', 'c'`), from a string literal (`consteval`), from an iterator range, from a range (`std::from_range`), copy |
| Capacity | `size()`, `length()`, `max_size()`, `empty()` — also usable as values: `decltype(s)::size` |
| Element access | `operator[]`, `at()`, `front()`, `back()` |
| Iteration | `begin()`, `end()`, `cbegin()`, `cend()`, `rbegin()`, `rend()`, `crbegin()`, `crend()` |
| Conversion | `c_str()`, `data()`, `view()`, implicit `operator std::string_view()` |
| Substrings | `substr<Pos, Count = N - Pos>()` *(extension)* |
| Concatenation | `fixed + fixed`, `fixed + char`, `char + fixed`, `fixed + literal`, `literal + fixed` |
| Comparison | `==`, `!=`, `<`, `<=`, `>`, `>=`, `<=>` against `fixed_string` and string literals |
| Streams | `operator<<` |
| Hashing | `std::hash<basic_fixed_string<...>>` |
| Formatting | `std::formatter<basic_fixed_string<...>>` (when `<format>` is available) |

### Compile-time properties

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // size is a compile-time constant
static_assert(s.size == 3);            // also usable as a value
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 characters + trailing '\0'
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

### Runtime strings

```cpp
std::optional<fxstr::fixed_string<4>> to_fixed(std::string_view text) {
    if (text.size() != 4) return std::nullopt;
    return fxstr::fixed_string<4>(text.begin(), text.end());
}
```

## Build from source

```bash
# Configure. The project does not assume a toolchain; pass yours:
xmake f -c -y --toolchain=gcc      # or: clang / msvc / mingw

# Default build: the header-only library only.
xmake

# Build and run every target.
xmake build -y fxstr_demo fxstr_test \
    example_01_compile_time example_02_runtime example_03_interop
xmake run fxstr_demo
xmake run example_01_compile_time
xmake run example_02_runtime
xmake run example_03_interop

# Run the self-test.
xmake test -y
```

`xmake project -k compile_commands` regenerates `compile_commands.json` (it is also
updated on every build), which gives clangd / clice full completion.

## Differences from P3094R6

| Topic | fxstr | P3094R6 |
| --- | --- | --- |
| Literal construction / comparison / concatenation | `consteval` | `consteval` |
| Substrings | `substr<Pos, Count>()` provided | not provided |
| `<format>` support | guarded by feature-test macro | always available |

The only functional extension is `substr`; everything else mirrors the proposal.

## Directory layout

```text
.
├── include/fixed_string.hpp    # the library (single header)
├── src/main.cpp                # demo: compile-time IPv4 parser
├── test/main.cpp               # self-test (compile-time + runtime checks)
├── examples/                   # three small, self-contained examples
├── ci/                         # consumer projects and header check used by CI
├── cmake/                      # CMake package config and pkg-config templates
├── ports/fxstr/                # vcpkg overlay port
├── CMakeLists.txt              # CMake INTERFACE target for FetchContent users
├── xmake.lua                   # build system: library, demo, tests, examples
├── CHANGELOG.md
├── LICENSE
└── COPYRIGHT
```

## License

MIT — see [LICENSE](LICENSE). Copyright (c) 2026 0329-at.
