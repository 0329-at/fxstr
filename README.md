# fixed_string

[![CI](https://github.com/0329-at/fixed_string/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fixed_string/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%2B-blue.svg)](#requirements)

**English** | [简体中文](README.zh-CN.md)

A zero-dependency, header-only **fixed-capacity string** for C++20 and newer. The length
is part of the type, so a `fixed_string` can be used as a non-type template parameter,
and construction, concatenation, comparison and substring all work during constant
evaluation. The interface follows [P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
(`std::basic_fixed_string`).

```cpp
#include <fixed_string.hpp>

template <fxstr::fixed_string Name, int Id>
struct event { /* ... */ };

using boot = event<"boot", 1>;           // the size is deduced: fixed_string<4>
constexpr auto greeting = "hello";       // fixed_string<5>
constexpr auto message = greeting + ", world"; // fixed_string<12>
static_assert(message == "hello, world");
```

## Highlights

- **Zero dependencies** — one header, standard library only.
- **Compile-time friendly** — the size is deduced from the initializer; the type is a
  structural type, so it works as a template parameter.
- **Always NUL-terminated** — `data()[size()]` is `'\0'`, so `c_str()` is safe.
- **No heap allocation** — characters live inside the object (`sizeof(fixed_string<N>) == N + 1`).
- **Standard interop** — implicit `std::string_view`, `std::hash`, `std::formatter`,
  iterators, ranges, stream output.
- **Safe contracts** — out-of-range access is checked during constant evaluation
  (compile error) and in debug builds (assertion).

## Requirements

- A C++20 compiler with concepts, ranges and three-way comparison:
  GCC ≥ 11, Clang ≥ 14, MSVC ≥ 19.30.
- `<format>` is used when the standard library provides it (GCC ≥ 13, Clang with
  libc++ ≥ 17, MSVC ≥ 19.30); on a standard library without `<format>` the header still
  works, only the `std::formatter` specialization is dropped.
- [xmake](https://xmake.io) ≥ 2.9 **only** to build the demo, tests and examples.
  The library itself is a single header and has no build requirements.

The configure step fails with a readable message when the selected compiler does not
provide C++20 support:

```text
error: fixed_string requires C++20 or newer (concepts, ranges, three-way comparison)
```

## Quick start

Copy `include/fixed_string.hpp` into your project, or add the `include/` directory to
the include path, then:

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. The size is deduced from the literal.
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. Use it as a non-type template parameter.
    static_assert(protocol.size() == 4);

    // 3. Concatenation keeps the size in the type: fixed_string<12>.
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 4. Substrings are computed at compile time as well.
    static_assert(header.substr<9, 2>() == "OK");

    // 5. Runtime interop: string_view, format and unordered_map keys.
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<4>, int> counters;
    ++counters[protocol];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(protocol));
}
```

Output:

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## Build, test and run

```bash
# Configure (pick the toolchain you have; no toolchain is assumed by the project).
xmake f -c -y --toolchain=gcc      # or: clang / msvc / mingw

# The default build only builds the header-only library target.
xmake

# Build and run every target.
xmake build -y fixed_string_demo fixed_string_test \
    example_01_compile_time example_02_runtime example_03_interop
xmake run fixed_string_demo
xmake run example_01_compile_time
xmake run example_02_runtime
xmake run example_03_interop

# Run the self-test.
xmake test -y
```

`xmake project -k compile_commands` regenerates `compile_commands.json` (it is updated
automatically on every build), which gives clangd / clice full completion.

## Integration

### xmake

```lua
add_includedirs("path/to/fixed_string/include")
-- or, when the checkout is a subdirectory:
add_includedirs("third_party/fixed_string/include")
```

### CMake

```cmake
include(FetchContent)
FetchContent_Declare(
    fixed_string
    GIT_REPOSITORY https://github.com/0329-at/fixed_string.git
    GIT_TAG        v1.0.0)
FetchContent_MakeAvailable(fixed_string)   # target: fixed_string

target_link_libraries(my_app PRIVATE fixed_string)
```

### Plain compiler flags

```bash
g++ -std=c++20 -Ipath/to/fixed_string/include main.cpp
```

## API overview

| Category | Members |
| --- | --- |
| Types | `basic_fixed_string<CharT, N>`, `fixed_string<N>`, `fixed_u8string`, `fixed_u16string`, `fixed_u32string`, `fixed_wstring` |
| Construction | from characters (`'a', 'b', 'c'`), from a string literal, from an iterator range, from a range (`std::from_range`), copy |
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

## Differences from P3094R6

| Topic | This library | P3094R6 |
| --- | --- | --- |
| Literal operations | `constexpr` | `consteval` |
| Substrings | `substr<Pos, Count>()` provided | not provided |
| `<format>` support | guarded by `__has_include(<format>)` | always available |

`constexpr` instead of `consteval` keeps runtime values usable: `runtime_str == "abc"` and
`runtime_str + "!"` compile, while constant expressions are still evaluated at compile time.

## Directory layout

```text
.
├── include/fixed_string.hpp    # the library (single header)
├── src/main.cpp                # demo: compile-time IPv4 parser
├── test/main.cpp               # self-test (compile-time + runtime checks)
├── examples/                   # three small, self-contained examples
├── xmake.lua                   # build system: library, demo, tests, examples
├── .github/workflows/ci.yml    # GCC / Clang / MSVC CI
├── LICENSE
└── COPYRIGHT
```

## License

MIT — see [LICENSE](LICENSE). Copyright (c) 2026 0329-at.
