// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// Library self-test, run by `xmake test` or `xmake run fxstr_test`.
// Everything that can be checked at compile time is a static_assert; runtime behavior
// (swap, at() exceptions, containers, formatting) lives in main().
// Runtime checks use check() instead of assert(): NDEBUG in release builds would erase assert.
#include <fixed_string.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace {

using fxstr::basic_fixed_string;
using fxstr::fixed_string;

// The version macros in the header must match the project version.
static_assert(FXSTR_VERSION_MAJOR == 1);
static_assert(FXSTR_VERSION_MINOR == 3);
static_assert(FXSTR_VERSION_PATCH == 0);
static_assert(fxstr::version == "1.3.0");

// A check that does not depend on NDEBUG.
void check(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "check failed: %s\n", what);
        std::abort();
    }
}

// ---------- Construction ----------
constexpr auto from_literal = basic_fixed_string{"hello"};  // the literal deduces the size
static_assert(from_literal.size == 5);
static_assert(from_literal.size() == 5);
static_assert(from_literal.length() == 5);
static_assert(from_literal.max_size() == 5);
static_assert(!from_literal.empty);

constexpr fixed_string<0> empty_string = "";
static_assert(empty_string.empty);
static_assert(empty_string.size == 0);

constexpr auto from_chars = basic_fixed_string{'a', 'b', 'c'};  // one character per argument
static_assert(from_chars == "abc");

constexpr std::array<char, 3> letters{'x', 'y', 'z'};
constexpr auto from_range = [] {
#if defined(__cpp_lib_containers_ranges)
    return fixed_string<3>(std::from_range, letters);
#else
    return fixed_string<3>(letters.begin(), letters.end());
#endif
}();
static_assert(from_range == "xyz");

constexpr fixed_string<3> from_iterators(letters.begin(), letters.end());
static_assert(from_iterators == "xyz");

constexpr fxstr::fixed_wstring wide = L"hi";
static_assert(wide.size == 2);

// Alias template CTAD (P1814R0): the length is deduced from the initializer, without an
// explicit <N>. This is why the library requires GCC 12 / Clang 19 / MSVC 19.27.
constexpr fxstr::fixed_string generated = "generated";
static_assert(generated.size == 9);
static_assert(generated == "generated");

// ---------- Element access ----------
static_assert(from_literal[0] == 'h');
static_assert(from_literal.front() == 'h');
static_assert(from_literal.back() == 'o');
static_assert(from_literal.at(1) == 'e');

// ---------- Iterators and ranges ----------
static_assert(std::ranges::size(from_literal) == 5);
static_assert(!std::ranges::empty(from_literal));
static_assert(*from_literal.begin() == 'h');
static_assert(*from_literal.rbegin() == 'o');
static_assert(std::string_view(from_literal.begin(), from_literal.end()) == "hello");

// ---------- Concatenation (all five overloads) ----------
static_assert((from_literal + from_chars) == "helloabc");
static_assert((from_literal + '!') == "hello!");
static_assert(('!' + from_literal) == "!hello");
static_assert((from_literal + " world") == "hello world");
static_assert(("world " + from_literal) == "world hello");
static_assert((from_literal + from_chars).size == 8);

// ---------- Comparison ----------
static_assert(from_literal == "hello");
static_assert(from_literal != "hellp");
static_assert(from_literal < "hellp");
static_assert(from_literal <= "hello");
static_assert(from_literal > "hella");
static_assert(from_literal >= "hello");
static_assert((from_literal <=> "hello") == 0);
static_assert((from_literal <=> "hellp") < 0);
static_assert(from_literal == fixed_string<5>{"hello"});

// ---------- substr (extension over P3094) ----------
static_assert(from_literal.substr<1, 3>() == "ell");
static_assert(from_literal.substr<2>() == "llo");
static_assert(from_literal.substr<5>().empty);

// ---------- Searching (extensions over P3094) ----------
static_assert(from_literal.starts_with("he"));
static_assert(from_literal.starts_with('h'));
static_assert(from_literal.ends_with("lo"));
static_assert(from_literal.ends_with('o'));
static_assert(from_literal.contains("ell"));
static_assert(from_literal.contains('l'));
static_assert(from_literal.find("l") == 2);
static_assert(from_literal.find('o', 3) == 4);
static_assert(from_literal.rfind("l") == 3);
static_assert(from_literal.rfind('l') == 3);
static_assert(from_literal.find("zz") == fxstr::fixed_string<5>::npos);
static_assert(from_literal.compare("hello") == 0);
static_assert(from_literal.compare("hellp") < 0);

// ---------- Compile-time hash (extension) ----------
static_assert(fxstr::hash{}(from_literal) == fxstr::hash{}("hello"));
static_assert(fxstr::hash{}(from_literal) == fxstr::hash{}(fixed_string<5>{"hello"}));
static_assert(fxstr::hash{}("") == fxstr::hash{}(fixed_string<0>{""}));

// ---------- Runtime factory (extension) ----------
static_assert(fxstr::to_fixed<5>("hello") == from_literal);

// ---------- Implicit conversion ----------
static_assert(std::string_view(from_literal) == "hello");

}  // namespace

int main() {
    // Literal construction is consteval (P3094R6), so runtime values are copies of
    // compile-time constants or are built from iterators / ranges.
    constexpr fixed_string<5> hello = "hello";
    constexpr fixed_string<5> world = "world";
    fixed_string<5> lhs = hello;
    fixed_string<5> rhs = world;

    // Non-member swap and member swap.
    fxstr::swap(lhs, rhs);
    check(lhs.view() == "world" && rhs.view() == "hello", "fxstr::swap");
    lhs.swap(rhs);
    check(lhs.view() == "hello" && rhs.view() == "world", "basic_fixed_string::swap");

    // at() throws std::out_of_range for an out-of-bounds index. When exceptions are
    // disabled the library terminates instead, so the throwing path is only compiled
    // with exception support enabled.
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
    bool threw = false;
    try {
        (void)lhs.at(5);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    check(threw, "at(5) should throw std::out_of_range");
#endif
    check(lhs.at(0) == 'h' && lhs.at(4) == 'o', "at() with valid indices");

    // to_fixed() accepts a runtime string_view; the size must match exactly.
    const std::string_view runtime_text = "world";
    const auto runtime_fixed = fxstr::to_fixed<5>(runtime_text);
    check(runtime_fixed.view() == "world", "to_fixed from string_view");

    // libstdc++'s std::hash<string_view>::operator() is not constexpr, so compare at runtime.
    check(std::hash<fixed_string<5>>{}(lhs) == std::hash<std::string_view>{}("hello"), "std::hash");

    // hash and operator== make fixed_string usable as an unordered_map key.
    std::unordered_map<fixed_string<5>, int> counts;
    counts[lhs] = 42;
    counts[hello] += 1;
    check(counts.size() == 1, "unordered_map key");
    check(counts.at(hello) == 43, "unordered_map value");

    // formatter
    check(std::format("{}", lhs) == "hello", "formatter {}");
    check(std::format("{:>7}|", lhs) == "  hello|", "formatter right alignment");
    check(std::format("{:<7}|", lhs) == "hello  |", "formatter left alignment");

    return 0;
}
