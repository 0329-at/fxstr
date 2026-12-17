# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

**English** | [简体中文](README.zh-CN.md)

A zero-dependency, header-only C++20 library providing the P3094R6
`fixed_string` interface. The capacity is part of the type, so a string can be passed as a
non-type template parameter and validated while the program is compiled.

The class also works in a freestanding implementation from C++23 on. In that mode the header
does not include `<ostream>` or `<stdexcept>`, `at()` is unavailable (the proposal marks it
freestanding-deleted), and neither `operator<<` nor the `std::formatter` specialization is
declared. See [Freestanding](#freestanding).

```cpp
#include <cstdint>
#include <fixed_string.hpp>

template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4()
{
    std::size_t parts = 0;
    std::size_t digits = 0;
    std::uint32_t value = 0;

    for (char c : Address.view()) {
        if (c == '.') {
            if (digits == 0 || value > 255) return false;
            ++parts;
            digits = 0;
            value = 0;
        } else if (c >= '0' && c <= '9') {
            if (digits == 3) return false;                  // more than three digits
            if (digits != 0 && value == 0) return false;    // leading zero
            value = value * 10 + static_cast<std::uint32_t>(c - '0');
            ++digits;
        } else {
            return false;
        }
    }
    return parts == 3 && digits != 0 && value <= 255;
}

constexpr fxstr::fixed_string dns = "10.0.0.1";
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
simply not declared. The examples print through `fmt` instead, so they build with a C++20
toolchain whose standard library has no `<format>` yet.

MSVC 19.27 deduces the length from a string literal, but not when the characters are
passed one by one (`fixed_string{'a', 'b'}`). This is a gap in MSVC's P1814R0
implementation that persists in every released version, so passing the length explicitly is
the only option there; GCC and Clang deduce both forms.

The configure step runs a small probe and stops with a readable message when the compiler
is older than the table above.

### Freestanding

With `-ffreestanding` and C++23 the library builds without the hosted facilities; the
standard library exposes `<string_view>` and friends to freestanding code from C++23 on.
In that mode:

- `at()` is deleted, as the proposal's `// freestanding-deleted` note requires;
- the `operator<<` overload and the `std::formatter` specialization are not declared.

`ci/freestanding-check.cpp` is compiled with `-ffreestanding` in CI to keep that promise.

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
    GIT_TAG v1.0.1)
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

Strings built at runtime use the iterator-pair or per-character constructor, because the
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

`basic_fixed_string<CharT, N>` holds exactly `N` characters plus a trailing `'\0'`. Every
member is `constexpr`; nothing allocates and no member is virtual.

```cpp
namespace fxstr {

template <class CharT, std::size_t N>
class basic_fixed_string;

template <std::size_t N> using fixed_string = basic_fixed_string<char, N>;
template <std::size_t N> using fixed_u8string = basic_fixed_string<char8_t, N>;
template <std::size_t N> using fixed_u16string = basic_fixed_string<char16_t, N>;
template <std::size_t N> using fixed_u32string = basic_fixed_string<char32_t, N>;
template <std::size_t N> using fixed_wstring = basic_fixed_string<wchar_t, N>;

}  // namespace fxstr
```

`size_type` is `std::size_t`, `difference_type` is `std::ptrdiff_t`. `iterator` is the same
type as `const_iterator`; the string is immutable after construction.

### Construction

```cpp
template <class... Chars>
    requires (std::same_as<Chars, CharT> && ...) && (sizeof...(Chars) == N)
constexpr explicit basic_fixed_string(Chars... chars) noexcept;

consteval basic_fixed_string(const CharT (&text)[N + 1]) noexcept;

template <std::input_iterator It, std::sentinel_for<It> S>
constexpr basic_fixed_string(It first, S last);

template <std::ranges::input_range R>
constexpr basic_fixed_string(std::from_range_t, R&& range);          // C++23
```

- **Per-character form** — one argument per character; the count must equal `N`.
- **String literal** — `consteval`, so the characters are copied while compiling. The
  literal's length must equal `N`.
- **Iterator pair** — copies exactly `N` characters and accepts single-pass input
  iterators; it is a precondition that the range contains exactly `N` characters.
- **Range** — the same contract behind `std::from_range`, available with C++23 ranges.
- The copy constructor and copy assignment are defaulted; the type is trivially copyable.

```cpp
constexpr fxstr::fixed_string<3> tag{'g', 'e', 't'};
constexpr fxstr::fixed_string<3> copy = tag;
const std::string source = "abc";
const fxstr::fixed_string<3> from_iterators(source.begin(), source.end());
```

The length is deduced from a literal through the alias template, `fxstr::fixed_string s =
"abc";`, that is P1814R0 (see Requirements). Passing the characters one by one is deduced
the same way on GCC and Clang; MSVC needs the explicit size.

### Capacity

```cpp
static constexpr std::integral_constant<size_type, N> size;
static constexpr std::integral_constant<size_type, N> length;
static constexpr std::integral_constant<size_type, N> max_size;
static constexpr std::bool_constant<N == 0> empty;
```

These are static data members, not functions, so both `s.size()` and `decltype(s)::size`
work without touching the object. `length` is spelled the same as in `std::string_view`.

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.size == 5);
static_assert(fxstr::fixed_string<0>::empty);
```

### Element access

```cpp
constexpr const_reference operator[](size_type pos) const;
constexpr const_reference at(size_type pos) const;   // freestanding-deleted
constexpr const_reference front() const;
constexpr const_reference back() const;
```

- `operator[]` does not check; `pos < N` is a precondition.
- `at` throws `std::out_of_range` when exceptions are enabled, calls `std::abort()` when
  they are disabled, and is deleted in a freestanding build.
- `front` and `back` require a non-empty string.

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(tag[1] == 'e');
static_assert(tag.front() == 'g');
static_assert(tag.back() == 't');
```

### Iterators

```cpp
constexpr const_iterator begin() const noexcept;
constexpr const_iterator end() const noexcept;
constexpr const_iterator cbegin() const noexcept;
constexpr const_iterator cend() const noexcept;
constexpr const_reverse_iterator rbegin() const noexcept;
constexpr const_reverse_iterator rend() const noexcept;
constexpr const_reverse_iterator crbegin() const noexcept;
constexpr const_reverse_iterator crend() const noexcept;
```

Contiguous and immutable: `&*begin() == data()` and `end() - begin() == N`.

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(*tag.begin() == 'g');
for (char c : tag) {
    // g, e, t
}
```

### Data and views

```cpp
constexpr const_pointer data() const noexcept;
constexpr const_pointer c_str() const noexcept;
constexpr std::basic_string_view<CharT> view() const noexcept;
constexpr operator std::basic_string_view<CharT>() const noexcept;
```

The array is always terminated: `data()[N] == '\0'`, which `c_str()` relies on. The
implicit conversion lets a `fixed_string` be passed to anything that takes a `string_view`.

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.view() == "fxstr");
std::string_view borrowed = name;
```

### Substring

```cpp
template <size_type Pos = 0, size_type Count = N - Pos>
constexpr basic_fixed_string<CharT, Count> substr() const noexcept;
```

Both arguments are template parameters, so the result type carries the exact length and no
runtime length is stored. `Pos <= N` and `Pos + Count <= N` are checked while compiling.

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
constexpr auto verb = request.substr<0, 3>();   // fxstr::fixed_string<3>
constexpr auto path = request.substr<4>();      // fxstr::fixed_string<6>
static_assert(verb == "GET");
static_assert(path == "/index");
```

### Searching

```cpp
static constexpr size_type npos = static_cast<size_type>(-1);

constexpr bool starts_with(std::basic_string_view<CharT> prefix) const noexcept;
constexpr bool starts_with(CharT ch) const noexcept;
constexpr bool ends_with(std::basic_string_view<CharT> suffix) const noexcept;
constexpr bool ends_with(CharT ch) const noexcept;
constexpr bool contains(std::basic_string_view<CharT> needle) const noexcept;
constexpr bool contains(CharT ch) const noexcept;
constexpr size_type find(std::basic_string_view<CharT> needle, size_type pos = 0) const noexcept;
constexpr size_type find(CharT ch, size_type pos = 0) const noexcept;
constexpr size_type rfind(std::basic_string_view<CharT> needle, size_type pos = npos) const noexcept;
constexpr size_type rfind(CharT ch, size_type pos = npos) const noexcept;
constexpr int compare(std::basic_string_view<CharT> other) const noexcept;
```

Each one forwards to the same `std::basic_string_view` operation, so `npos` has the value
`std::basic_string_view<CharT>::npos` and the results match the standard library.

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
static_assert(request.starts_with("GET"));
static_assert(request.ends_with("dex"));
static_assert(request.contains('/'));
static_assert(request.find('/') == 4);
static_assert(request.rfind('.') == fxstr::fixed_string<11>::npos);
```

### Concatenation

```cpp
template <std::size_t N2>
constexpr basic_fixed_string<CharT, N + N2>
operator+(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept;

constexpr basic_fixed_string<CharT, N + 1>
operator+(const basic_fixed_string& lhs, CharT rhs) noexcept;

constexpr basic_fixed_string<CharT, 1 + N>
operator+(CharT lhs, const basic_fixed_string& rhs) noexcept;

template <std::size_t N2>
consteval basic_fixed_string<CharT, N + N2 - 1>
operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept;

template <std::size_t N1>
consteval basic_fixed_string<CharT, N1 + N - 1>
operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept;
```

The result length is computed while compiling. Overloads that take a literal are `consteval`,
so they cannot be used at runtime; build a `constexpr` string first.

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(verb + suffix == "GET /index");
static_assert(verb + " /index" == "GET /index");   // consteval overload
static_assert('#' + verb == "#GET");
```

`fxstr::concat` joins any number of parts in a single pass, so the cost grows with the
total number of characters instead of the square of the chain length.

```cpp
template <class... Parts>
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string and single-character parts
template <class... Parts>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // when a part is a character array
```

- Parts are `fixed_string`s, character arrays (string literals or array variables) or single
  characters of the supported character types (`char`, `wchar_t`, `char8_t`, `char16_t`,
  `char32_t`); all of them must use the same character type, and there must be at least one.
  Other scalar types, pointers and non-character arrays or `fixed_string`s are rejected.
- The result is a `basic_fixed_string<CharT, total>` (a `fixed_string` when the character
  type is `char`) whose length is the sum of the part lengths, computed while compiling. The
  overload that takes a character array is `consteval`, like the literal overloads of
  `operator+`, and requires every array part to be NUL-terminated.

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```

### Comparison

```cpp
template <std::size_t N2>
constexpr bool operator==(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;

template <std::size_t N2>
constexpr auto operator<=>(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
```

Literal overloads of `==` and `<=>` are `consteval`, so they only work in constant
expressions; compare through `view()` at runtime. Ordering is lexicographical.

```cpp
constexpr fxstr::fixed_string<3> a = "abc";
constexpr fxstr::fixed_string<4> b = "abcd";
static_assert(a < b);
static_assert(a == "abc");
```

### Hashing, formatting and stream output

```cpp
template <class CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>>
    : std::hash<std::basic_string_view<CharT>> {};

template <class CharT, std::size_t N>
struct std::formatter<fxstr::basic_fixed_string<CharT, N>, CharT>
    : std::formatter<std::basic_string_view<CharT>, CharT> {};
```

`std::hash` is shared with `std::string_view`, so equal strings hash equally and the string
can be used as an unordered container key. `std::formatter` is present when `<format>` is
available and supports width, alignment and fill.

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;   // hash + equality
std::cout << name << '\n';                                // operator<<
std::format("{:>8}", name);                               // "   fxstr"
```

### Swapping

```cpp
constexpr void swap(basic_fixed_string& other) noexcept;

template <class CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept;
```

Exchanges the characters in place; both strings must have the same type.

```cpp
constexpr fxstr::fixed_string<3> left_source = "abc";
constexpr fxstr::fixed_string<3> right_source = "xyz";
fxstr::fixed_string<3> left = left_source;
fxstr::fixed_string<3> right = right_source;
left.swap(right);   // left == "xyz"
```

## Configuration

| Macro             | Default | Effect |
| ----------------- | ------- | ------ |
| `FXSTR_ASSERT`    | `assert` | Called when a runtime precondition fails. |
| `FXSTR_NO_CHECKS` | not defined | Removes the checks entirely; a violated precondition becomes undefined behaviour. |

Exceptions are not required. `at` throws `std::out_of_range` when exceptions are enabled
and calls `std::abort()` otherwise. Precondition violations are compile errors during
constant evaluation and terminate the process at runtime.

## Compile-time semantics

Following P3094R6, the literal constructor and the operators taking string literals are
`consteval`, so every call requires its arguments to be constant expressions. Building a
`fixed_string` from a literal is fine — the literal makes the call a constant expression —
but combining a runtime object with a literal, by concatenation or comparison, fails to
compile:

```cpp
fxstr::fixed_string<3> a{"abc"};   // ok: the literal makes the consteval call a constant expression

void f(fxstr::fixed_string<3> runtime_value)
{
    auto bad = runtime_value + "de";         // error: consteval call is not a constant expression
    bool bad2 = runtime_value == "abc";      // error: same
    bool ok = runtime_value.view() == "abc"; // ok: compare through view()
}
```

## Building from source

```bash
xmake f -y                        # Windows without MSVC: xmake f -p mingw -y
xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake run example_02_http_request
xmake test
```

`--cxxstd=c++23` (or `c++26`) switches the tests and the examples to another standard:

```bash
xmake f -y --cxxstd=c++23
```

The examples are also buildable with CMake (they need a fmt package, found with
`find_package(fmt CONFIG REQUIRED)`):

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
./build/example_01_unit_symbols
```

## Tests

The test suite uses GoogleTest and fmt, which xmake installs automatically:

```bash
xmake test
xmake run fxstr_test --gtest_filter='Search.*'
```

| File | Covers |
| ---- | ------ |
| `test/construction_test.cpp` | constructors and deduction guides |
| `test/access_test.cpp` | capacity, element access, iterators, substrings |
| `test/search_test.cpp` | `starts_with`, `ends_with`, `contains`, `find`, `rfind`, `compare` |
| `test/search_differential_test.cpp` | the search helpers checked against `std::string_view` on random input |
| `test/interop_test.cpp` | concatenation, comparison, swap, hashing, formatting |
| `test/spec_test.cpp` | the member types, capacity members and signatures required by P3094R6 |
| `test/concat_test.cpp` | `concat` agrees with the `operator+` chain |

`test/negative/` is a small CMake project whose snippets are all misuses that must fail to
compile; the configure step fails if one of them is accepted. `ci/freestanding-check.cpp`
is compiled with `-ffreestanding` for the same reason.

## Differences from P3094R6

| Feature | fxstr | P3094R6 |
| ------- | ----- | ------- |
| `substr<Pos, Count>` | provided | not provided |
| Searching helpers | provided | not provided |
| `concat(...)` | provided | not provided |
| `npos` | provided | not provided |
| Non-member `swap` (ADL) | provided | not provided |
| Streams for `char8_t`, `char16_t`, `char32_t` | dedicated `static_assert` diagnostic | not provided |
| Compile-time size check for `std::array` sources | provided | not provided |
| Contract checks (`FXSTR_ASSERT`, `FXSTR_NO_CHECKS`) | provided, configurable | unspecified behaviour only |

Literal construction, comparison and concatenation are `consteval` in both, and both
require alias-template CTAD.

## Project layout

```
include/fixed_string.hpp   the library
test/                      GoogleTest suite and the negative compile tests
examples/                  unit symbols, HTTP request line, runtime dispatch
bench/                     compile-time benchmark: probes, measure.py and results
ci/                        compile checks and the CMake consumer
cmake/                     package configuration and pkg-config template
ports/fxstr/               vcpkg overlay port
```

## License

MIT. See [LICENSE](LICENSE).
