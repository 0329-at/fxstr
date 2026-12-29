<!-- SPDX-License-Identifier: LicenseRef-MITNC-1.1 -->
<!-- Copyright (c) 2026 0329-at -->
# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MITNC-1.1](https://img.shields.io/badge/License-MITNC--1.1-red.svg)](LICENSE)

**English** | [简体中文](README.zh-CN.md)

A zero-dependency, header-only C++20 library providing the P3094R6 `fixed_string` interface. The length is part of the type; a string can be passed as a non-type template parameter (NTTP) and checked at compile time.

This guide is organized around getting started and understanding the design; the [API quick reference](#api-quick-reference) below lists the key signatures of every member.

## Contents

- [Why it exists](#why-it-exists)
- [Quick start](#quick-start)
- [Typical use cases](#typical-use-cases)
- [Design notes](#design-notes)
- [API quick reference](#api-quick-reference)
- [Common pitfalls](#common-pitfalls)
- [Building and testing](#building-and-testing)
- [Project layout](#project-layout)
- [License](#license)

## Why it exists

C++20 non-type template parameters (NTTPs) must be structural types, and none of the existing string types fits:

- `const char*` does not work: the standard forbids a pointer NTTP from pointing at a string literal, and the address of a literal is implementation-defined and may differ across translation units.
- `std::array<char, N>` needs one type per length and still leaves the trailing `'\0'` and comparisons to you.
- `std::string_view` has to wait for P3861R1 in C++26, and its equivalence compares pointers rather than contents.

So why not make it a view?

- 16 bytes (on a 64-bit platform) is bigger than a short string itself;
- concatenation and substring results risk dangling;
- NTTP equivalence would compare addresses.

The conclusion: `fixed_string` is a string whose length lives in the type, whose contents compare by value, and which can be used as a template argument.

## Quick start

### Installation

#### Copy the header

```cpp
// Add path/to/fxstr/include to the include path, then:
#include <fixed_string.hpp>
```

#### xmake

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

#### CMake

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.1.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

`add_subdirectory(path/to/fxstr)` works the same way. After `cmake --install`, the package is found with `find_package(fxstr 1.0 CONFIG REQUIRED)` and the same `fxstr::fxstr` target; the install also provides `fxstr.pc` for pkg-config.

### First example

Validate IPv4 at compile time with `consteval`:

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

### Requirements

The length is deduced from the initializer (`fxstr::fixed_string s = "abc";`), which relies on class template argument deduction (CTAD) for alias templates (P1814R0). A compiler version that implements this feature is the minimum requirement:

| Compiler | Minimum version |
| -------- | --------------- |
| GCC | 13.1 |
| Clang | 19.1 |
| MSVC | 19.27 (VS 2019 16.7) |
| Apple Clang | 17.0 (Xcode 16.3) |

`std::format` support is optional: it is enabled when the standard library provides `<format>`, and otherwise no `std::formatter` specialization is declared. The examples print with fmt, so they do not require `<format>` from the standard library. On MSVC 19.27 (and every released version so far) the per-character form cannot deduce the length. See "Common pitfalls" for details.

## Typical use cases

### Unit symbols

Put the symbol into the type as an NTTP, so a wrong symbol fails to compile:

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
```

### Compile-time HTTP request line parsing

Use `find` and `substr<Pos, Count>()` to move the HTTP request-line format checks from runtime to compile time: `Pos` and `Count` of `substr` are template parameters, so the result type carries its length; inside a dependent template, a member template is called as `.template substr<...>()`.

```cpp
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

### Runtime command dispatch

Commands known only at runtime use `fixed_string<4>` as the key: `std::hash` shares its implementation with `std::string_view`, so strings with equal contents hash the same and can go straight into `std::unordered_map`. At runtime it is constructed from iterators: the constructor accepts a `single-pass input iterator` and a `sentinel`, and checks the length as it copies.

```cpp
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

void dispatch(std::istream& input)
{
    const command verb{std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>()};
    if (const auto it = routes.find(verb); it != routes.end()) {
        fmt::println("{}", it->second.action);
    }
}
```

## Design notes

### Types and constraints

`basic_fixed_string<CharT, N>` stores `N` characters and a trailing `'\0'` directly in the object:

| Property | Constraint |
| -------- | ---------- |
| `data_` | public and the only data member (a structural type requires public members) |
| Size | `sizeof(basic_fixed_string<CharT, N>) == N + 1` |
| Copy | trivially copyable: a copy is a byte copy |
| Layout | standard layout |
| Default construction | none except for `fixed_string<0>` (the empty argument call for `fixed_string<0>` lands on the per-character constructor) |
| Mutability | read-only: no member modifies a character, and iterators only read (`iterator` is just `const CharT*`) |
| Value semantics | every copy is independent |
| Allocation | No direct `new`: `operator new` and `operator new[]` are deleted at class scope. The object can still be stored in standard containers, or constructed on existing storage with `std::construct_at` or placement new |

"No direct `new`" rules out `new fxstr::fixed_string<N>`. Standard containers allocate storage themselves and construct the element in place with `::new (address) object(...)`; `std::construct_at` does the same. When writing placement new yourself, write `::new`: the deleted class-scope `operator new` hides the unqualified form.

### Compile-time semantics and the `consteval` boundary

As in P3094R6, the literal constructor and the operators that take a literal (`+`, `==`, `<=>`) are `consteval`, so a call requires its arguments to be constant expressions. Constructing a runtime object from a literal is allowed (`a{"abc"}` and `b("abc")` both compile); what actually fails to compile is combining a runtime object with a literal, or comparing it against one, with the error `call to consteval function ... is not a constant expression`:

```cpp
fxstr::fixed_string<3> a{"abc"};   // OK: the literal makes the consteval call a constant expression
fxstr::fixed_string<3> b("abc");   // OK

void f(fxstr::fixed_string<3> runtime_value)
{
    auto bad = runtime_value + "de";         // error: the consteval call is not a constant expression
    bool bad2 = runtime_value == "abc";      // error: same as above
    bool ok = runtime_value.view() == "abc"; // OK: compare through view()
}
```

What works at runtime: construct from an iterator pair, copy an existing `constexpr` value, or compare through `view()`.

### Single-pass construction and `concat`

Each step of a chained `operator+` copies every character accumulated so far into a new value, so the total number of copies grows quadratically with the chain length. `concat` walks the parts once and writes them straight into the result; the total grows linearly with the number of characters.

```cpp
template <class... Parts>
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string and single-character arguments
template <class... Parts>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // when any argument is a character array
```

- Arguments can be `fixed_string`, character arrays (string literals or array variables) or single characters; characters must use a supported character type (`char`, `wchar_t`, `char8_t`, `char16_t`, `char32_t`), all arguments must share one character type, and there must be at least one argument.
- Other scalar types, pointers, and arrays or `fixed_string`s of non-character types are rejected.
- The result is `basic_fixed_string<CharT, total>` (`fixed_string` when the character type is `char`); its length is the sum of the part lengths, computed at compile time.
- When any argument is a character array the `consteval` overload is chosen, consistent with the literal overloads of `operator+`; every array part must be NUL-terminated.

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```

### Contract checks

Preconditions are configured with `FXSTR_ASSERT`; defining `FXSTR_NO_CHECKS` removes the checks entirely:

| Macro | Default | Effect |
| ----- | ------- | ------ |
| `FXSTR_ASSERT` | `assert` | Called when a runtime precondition does not hold. |
| `FXSTR_NO_CHECKS` | undefined | Removes the checks entirely; a violated precondition is undefined behaviour. |

Exceptions are not required: when enabled, `at()` throws `std::out_of_range`; otherwise it calls `std::abort()`. A precondition violated during constant evaluation is a compile error; at runtime it terminates the process.

### Differences from P3094R6

On top of P3094R6, fxstr provides the extensions in the table below; the non-member `swap` is found via ADL (argument-dependent lookup).

| Feature | fxstr | P3094R6 |
| ------- | ----- | ------- |
| `substr<Pos, Count>` | Provided | Not provided |
| Searching functions | Provided | Not provided |
| `concat(...)` | Provided | Not provided |
| `npos` | Provided | Not provided |
| Non-member `swap` (ADL) | Provided | Not provided |
| Stream output for `char8_t`, `char16_t`, `char32_t` | A dedicated `static_assert` diagnostic | Not provided |
| Contract checks (`FXSTR_ASSERT`, `FXSTR_NO_CHECKS`) | Provided, configurable | Only specifies undefined behaviour |

Literal construction, comparison and concatenation are `consteval` in both, and both rely on alias template CTAD.

## API quick reference

Grouped by purpose into 11 sections; each lists only the key signatures. `fixed_string<N>` is an alias template for `basic_fixed_string<char, N>`, and likewise for the other character types.

### Construction

Per-character form, `consteval` literal, iterator pair; the length can be deduced from a literal (alias template CTAD).

```cpp
constexpr explicit basic_fixed_string(Chars... chars) noexcept;     // one character per argument, exactly N
consteval basic_fixed_string(const CharT (&text)[N + 1]) noexcept;  // literal, constant expressions only
constexpr basic_fixed_string(It first, S last);                     // iterator pair, length must be exactly N
```

```cpp
std::string_view input = "runtime";
fxstr::fixed_string<7> text(input.begin(), input.end());
```

```cpp
constexpr fxstr::fixed_string<3> tag{'g', 'e', 't'};
constexpr fxstr::fixed_string<3> copy = tag;
const std::string source = "abc";
const fxstr::fixed_string<3> from_iterators(source.begin(), source.end());
```

### Capacity

`size`, `length`, `max_size` and `empty` are static data members (`std::integral_constant` / `std::bool_constant`), usable both as values and as calls: `s.size` and `s.size()` both work.

```cpp
static constexpr std::integral_constant<size_type, N> size, length, max_size;
static constexpr std::bool_constant<N == 0> empty;
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.size == 5);
static_assert(fxstr::fixed_string<0>::empty);
```

### Element access

Reads a single character; `operator[]` does not throw — a violated precondition is handled by the contract check (terminates by default, undefined behaviour under `FXSTR_NO_CHECKS`).

```cpp
constexpr const_reference operator[](size_type pos) const;  // precondition pos < N, handled by the contract check (terminates by default)
constexpr const_reference at(size_type pos) const;          // throws std::out_of_range when out of range
constexpr const_reference front() const;                    // precondition: non-empty
constexpr const_reference back() const;                     // precondition: non-empty
```

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(tag[1] == 'e');
static_assert(tag.front() == 'g');
static_assert(tag.back() == 't');
```

### Iterators

`iterator` and `const_iterator` are the same type, `const CharT*`: they only read, and characters cannot be modified through an iterator. Characters are stored contiguously, `begin()` points at `data()` and `end()` points at `data() + N`, so random access, range-based `for` loops and standard algorithms all work.

```cpp
constexpr const_iterator begin() const noexcept;            // also end / cbegin / cend
constexpr const_reverse_iterator rbegin() const noexcept;   // also rend / crbegin / crend
```

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(*tag.begin() == 'g');
for (char c : tag) {
    // g, e, t
}
```

### Data and views

Exposes the underlying character array and a `std::basic_string_view`; `data()[N] == '\0'` always holds.

```cpp
constexpr const_pointer data() const noexcept;                      // data()[N] == '\0'
constexpr const_pointer c_str() const noexcept;
constexpr std::basic_string_view<CharT> view() const noexcept;
constexpr operator std::basic_string_view<CharT>() const noexcept;  // implicit conversion
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.view() == "fxstr");
std::string_view borrowed = name;
```

### Substring

`Pos` and `Count` of `substr<Pos, Count>()` are both template parameters; the result type carries its length, and out-of-range indices are checked at compile time (`Pos <= N`, `Pos + Count <= N`).

```cpp
template <size_type Pos = 0, size_type Count = N - Pos>
constexpr basic_fixed_string<CharT, Count> substr() const noexcept;
```

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
constexpr auto verb = request.substr<0, 3>();   // fxstr::fixed_string<3>
constexpr auto path = request.substr<4>();      // fxstr::fixed_string<6>
static_assert(verb == "GET");
static_assert(path == "/index");
```

### Searching

Everything forwards to the same-named `std::basic_string_view` operation; `npos` has the same value.

```cpp
static constexpr size_type npos = static_cast<size_type>(-1);
constexpr bool starts_with(std::basic_string_view<CharT> prefix) const noexcept;  // also a CharT overload, plus ends_with / contains
constexpr size_type find(std::basic_string_view<CharT> needle, size_type pos = 0) const noexcept;  // also a CharT overload; rfind defaults pos = npos
constexpr int compare(std::basic_string_view<CharT> other) const noexcept;
```

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
static_assert(request.starts_with("GET"));
static_assert(request.ends_with("dex"));
static_assert(request.contains('/'));
static_assert(request.find('/') == 4);
static_assert(request.rfind('.') == fxstr::fixed_string<11>::npos);
```

```cpp
constexpr fxstr::fixed_string url = "https://example.com/index.html";

static_assert(url.starts_with("https://"));
static_assert(url.ends_with(".html"));
static_assert(url.find("example") == 8);
static_assert(url.substr<8, 7>() == "example");
```

### Concatenation

`operator+` has five overloads and `concat` has two; the result length is computed at compile time, and overloads that take a literal or character array are `consteval`.

```cpp
template <std::size_t N2>
constexpr basic_fixed_string<CharT, N + N2> operator+(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
constexpr basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string&, CharT) noexcept;  // a separate overload puts the character on the left
template <std::size_t N2>
consteval basic_fixed_string<CharT, N + N2 - 1> operator+(const basic_fixed_string&, const CharT (&rhs)[N2]) noexcept;  // a separate overload puts the literal on the left
template <class... Parts> [[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string and single characters
template <class... Parts> [[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // when any argument is a character array
```

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(verb + suffix == "GET /index");
static_assert(verb + " /index" == "GET /index");   // the consteval overload
static_assert('#' + verb == "#GET");
```

```cpp
constexpr fxstr::fixed_string method = "GET";
constexpr fxstr::fixed_string path = "/users/42";
constexpr auto request_line = method + ' ' + path;
static_assert(request_line == "GET /users/42");
```

### Comparison

`operator==` and `operator<=>` compare across lengths and order lexicographically; the overloads against literals are `consteval`.

```cpp
template <std::size_t N2>
constexpr bool operator==(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
template <std::size_t N2>
constexpr auto operator<=>(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
template <std::size_t N2>
consteval bool operator==(const basic_fixed_string&, const CharT (&rhs)[N2]) noexcept;  // operator<=> likewise
```

```cpp
constexpr fxstr::fixed_string<3> a = "abc";
constexpr fxstr::fixed_string<4> b = "abcd";
static_assert(a < b);
static_assert(a == "abc");
```

### Hashing, formatting and stream output

`std::hash` shares its implementation with `std::string_view`, so strings with equal contents can be used directly as keys in unordered containers; `std::formatter` is declared when the standard library provides `<format>`, and `operator<<` is always provided.

```cpp
template <class CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>> : std::hash<std::basic_string_view<CharT>> {};

template <class CharT, std::size_t N>
struct std::formatter<fxstr::basic_fixed_string<CharT, N>, CharT>
    : std::formatter<std::basic_string_view<CharT>, CharT> {};  // when <format> is available

friend std::basic_ostream<CharT>& operator<<(std::basic_ostream<CharT>& os,
                                             const basic_fixed_string& str);
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;   // hash and equality
std::cout << name << '\n';                                // operator<<
std::format("{:>8}", name);                               // "   fxstr"
```

```cpp
std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
```

### Swapping

The member `swap` and the non-member `swap` (ADL) exchange characters in place; both strings must have the same type.

```cpp
constexpr void swap(basic_fixed_string& other) noexcept;
template <class CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept;
```

```cpp
constexpr fxstr::fixed_string<3> left_source = "abc";
constexpr fxstr::fixed_string<3> right_source = "xyz";
fxstr::fixed_string<3> left = left_source;
fxstr::fixed_string<3> right = right_source;
left.swap(right);   // left == "xyz"
```

## Common pitfalls

1. A `consteval` call requires its arguments to be constant expressions: constructing a runtime object from a literal is fine (`fxstr::fixed_string<3> a{"abc"};` compiles), but combining or comparing a runtime object with a literal (`a + "de"`, `a == "abc"`) fails with `call to consteval function ... is not a constant expression`; compare through `view()`, or copy from an existing `constexpr` value first.
2. MSVC 19.27 and every released version so far cannot deduce the length from the per-character form (`fxstr::fixed_string{'a', 'b'}`); spell it explicitly (`fxstr::fixed_string<2>{'a', 'b'}`). GCC and Clang deduce both the literal and the per-character form.
3. Different lengths are different types: `fixed_string<3>` cannot be passed directly where `fixed_string<4>` is expected; when you need another length, construct it from a literal, cut a longer string with `substr<Pos, Count>()`, or construct from a runtime input range with an iterator pair.
4. After defining `FXSTR_NO_CHECKS` a violated precondition is undefined behaviour: for example, calling `operator[](5)` on a string of length 3 no longer triggers a check and reads out of bounds directly (`at()` is not affected by this macro; it still throws `std::out_of_range` or terminates the process).
5. `concat` requires all arguments to share one character type and rejects scalars, pointers, and arrays or `fixed_string`s of non-character types.

## Building and testing

The tests use GoogleTest and the examples print with fmt; xmake installs both automatically through `add_requires`:

```bash
xmake f -y                        # on Windows without MSVC use xmake f -p mingw -y instead
xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake run example_02_http_request
xmake test
```

The test and example targets are opt-in, so a bare `xmake` builds only the library itself.

CMake builds the same tests and examples. GoogleTest 1.17.0 and fmt 12.2.1 are taken from the system when `find_package` finds them and fetched with `FetchContent` otherwise:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/example_02_http_request
```

`-DFXSTR_BUILD_TESTS=OFF` or `-DFXSTR_BUILD_EXAMPLES=OFF` skips either half; both are on by default in a standalone build and off when fxstr is added as a subdirectory. CTest runs the GoogleTest binary and `test/negative/`. `cmake --install build` installs the header, the CMake package and `fxstr.pc`.

Run a single test suite:

```bash
xmake run fxstr_test --gtest_filter='Search.*'
```

| File | Coverage |
| ---- | -------- |
| `test/construction_test.cpp` | Constructors and deduction guides |
| `test/access_test.cpp` | Capacity, element access, iterators, substring |
| `test/search_test.cpp` | `starts_with`, `ends_with`, `contains`, `find`, `rfind`, `compare` |
| `test/search_differential_test.cpp` | Searching functions compared item by item against `std::string_view` on random input |
| `test/interop_test.cpp` | Concatenation, comparison, `swap`, hashing, formatting |
| `test/spec_test.cpp` | Member types, capacity members and function signatures required by P3094R6 |
| `test/concat_test.cpp` | Agreement between `concat` and chains of `operator+` |

`test/negative/` is a standalone CMake script: each snippet is a misuse that must fail to compile, and the configure step fails if any snippet is accepted. Run it with `cmake -S test/negative -B negative`.

## Project layout

```text
include/fixed_string.hpp   the library
CMakeLists.txt             CMake build, tests, install and package config
cmake/                     CMake package config and pkg-config templates
test/                      GoogleTest suite and negative compile tests
examples/                  unit symbols, HTTP request line, runtime dispatch
ci/cmake-consumer/         installed-package consumer built by CI
```

## License

[MITNC-1.1](LICENSE) (MIT + No Capture): MIT-style permissive terms for everyone except
an "Excluded Party" — an entity whose Controlled Group trains, post-trains or
commissions a general-purpose or foundation model on publicly available third-party
works and then either restricts lawful research on that model while keeping an
internal or privileged model unrestricted (Section 2(a)(i)), or offers a frontier
model only to an exclusive group while withholding substantially equivalent
capabilities from the public (Section 2(a)(ii)). Rights lost that way come back under
the exit ramp in Section 2(e). MITNC-1.1 is a source-available license derived from
MIT, not an OSI-approved open-source license. The full terms, including the notice and
flow-down conditions, are in [LICENSE](LICENSE).
