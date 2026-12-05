// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// fixed_string.hpp -- a zero-dependency, header-only fixed-capacity string for C++20.
//
// The interface follows the P3094R6 proposal. Extensions are marked in the class:
//   * substr<Pos, Count>() and the searching helpers (starts_with, ends_with, contains,
//     find, rfind, compare);
//   * fxstr::hash, a constexpr FNV-1a hash next to the std::hash specialization;
//   * to_fixed<N>(), a runtime factory for converting a string view.
// from_range construction and the std::formatter specialization are guarded by feature-test
// macros, so the header also builds with C++20 standard libraries that ship less than C++23.
// Literal construction, comparison and concatenation are consteval, exactly as the
// proposal specifies.
#pragma once

// Library version. Keep in sync with CMakeLists.txt and xmake.lua (checks live in the test).
#define FXSTR_VERSION_MAJOR 1
#define FXSTR_VERSION_MINOR 3
#define FXSTR_VERSION_PATCH 0
#define FXSTR_VERSION "1.3.0"

#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <ostream>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

// <format> is optional: with a C++20 toolchain that does not ship it yet, the header
// still provides everything else; only the std::formatter specialization is dropped.
#if defined(__has_include)
#if __has_include(<format>)
#include <format>
#define FXSTR_HAS_FORMAT 1
#endif
#else
#include <format>
#define FXSTR_HAS_FORMAT 1
#endif

// C++26 supports [[nodiscard("reason")]]; older standards fall back to a plain [[nodiscard]].
#if __cplusplus > 202302L
#define FXSTR_NODISCARD(message) [[nodiscard(message)]]
#else
#define FXSTR_NODISCARD(message) [[nodiscard]]
#endif

// Contract checks are configurable per build:
//   * define FXSTR_NO_CHECKS to compile them out entirely -- a violated precondition is
//     then undefined behaviour, as in the proposal; use it for release or embedded builds
//     where the branches are not acceptable;
//   * define FXSTR_ASSERT(condition) to replace the debug assertion handler.
#ifndef FXSTR_ASSERT
#define FXSTR_ASSERT(condition) assert(condition)
#endif

namespace fxstr {

namespace detail {

// Runtime-only fallback for a violated contract. Calling a non-constexpr function is
// what turns the violation into a compile-time diagnostic; the caller never reaches it
// at runtime, where the assertion below terminates instead.
[[noreturn]] inline void contract_violation() noexcept { std::abort(); }

// Contract check: a violation is a compile error during constant evaluation and
// immediate termination at runtime (in debug builds it trips the assertion first).
// With FXSTR_NO_CHECKS the whole check disappears.
constexpr void expects([[maybe_unused]] bool condition) {
#if defined(FXSTR_NO_CHECKS)
    return;
#else
    if (condition)
        return;
    if (std::is_constant_evaluated())
        contract_violation();
    FXSTR_ASSERT(condition);
    std::abort();
#endif
}

// Runtime-only failure path for at(). It lives outside the constexpr function on
// purpose: a throw inside a constexpr function makes GCC 11 + PIE emit a text
// relocation against the exception's typeinfo, which the linker rejects.
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
[[noreturn]] inline void throw_out_of_range() { throw std::out_of_range("basic_fixed_string::at"); }
#endif

}  // namespace detail

// Version of this header as a string_view, for runtime reporting.
inline constexpr std::string_view version = FXSTR_VERSION;

/**
 * @brief Fixed-capacity string with the size encoded in the type.
 *
 * Satisfies the P3094R6 requirements for std::basic_fixed_string: it is a structural
 * type (usable as a non-type template parameter), immutable, contiguous, and always
 * followed by a value-initialized '\0' after [data(), data() + size()).
 *
 * @tparam CharT character type
 * @tparam N     number of characters, excluding the trailing '\0'
 */
template <typename CharT, std::size_t N>
class basic_fixed_string {
public:
    // The data member must be public for the type to remain a structural type,
    // which is what allows it to be used as a non-type template parameter.
    CharT data_[N + 1] = {};

    // C++26 allows deleting allocation with a reason; on older standards the message
    // is not available but the overloads are still deleted. Only the ordinary new is
    // removed: placement new must stay available so containers can store the object.
#if __cplusplus > 202302L
    void* operator new(std::size_t) = delete (
        "fixed_string stores its characters inside the object; heap allocation is unnecessary");
    void* operator new[](std::size_t) = delete (
        "fixed_string stores its characters inside the object; heap allocation is unnecessary");
#else
    void* operator new(std::size_t) = delete;
    void* operator new[](std::size_t) = delete;
#endif

    // ---------- Type aliases ----------
    using value_type = CharT;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using reference = value_type&;
    using const_reference = const value_type&;
    using const_iterator = const value_type*;
    using iterator = const_iterator;  // immutable: iterator and const_iterator are the same type
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    using reverse_iterator = const_reverse_iterator;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;

    // ---------- Construction and assignment ----------
    // One character per argument: basic_fixed_string<'a', 'b', 'c'>.
    template <std::same_as<CharT>... Chars>
        requires(sizeof...(Chars) == N) && (... && !std::is_pointer_v<Chars>)
    constexpr explicit basic_fixed_string(Chars... chars) noexcept : data_{chars..., CharT{}} {}

    // From a character array whose extent is exactly N + 1 (the last element is '\0').
    // consteval, as required by P3094R6: a literal is always known at compile time.
    consteval basic_fixed_string(const CharT (&txt)[N + 1]) noexcept {
        detail::expects(txt[N] == CharT{});
        for (std::size_t i = 0; i < N; ++i) {
            data_[i] = txt[i];
        }
    }

    // From an iterator/sentinel pair.
    template <std::input_iterator It, std::sentinel_for<It> S>
        requires std::same_as<std::iter_value_t<It>, CharT>
    constexpr basic_fixed_string(It begin, S end) {
        detail::expects(std::distance(begin, end) == static_cast<difference_type>(N));
        for (auto it = data_; begin != end; ++begin, ++it) {
            *it = *begin;
        }
    }

    // From a range (C++23 std::from_range; not declared when the library lacks it).
#if defined(__cpp_lib_containers_ranges)
    template <std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<R>, CharT>
    constexpr basic_fixed_string(std::from_range_t, R&& range) {
        detail::expects(std::ranges::size(range) == N);
        for (auto it = data_; auto&& value : std::forward<R>(range)) {
            *it++ = std::forward<decltype(value)>(value);
        }
    }
#endif

    constexpr basic_fixed_string(const basic_fixed_string&) noexcept = default;
    constexpr basic_fixed_string& operator=(const basic_fixed_string&) noexcept = default;

    // ---------- Iterators ----------
    [[nodiscard]] constexpr const_iterator begin() const noexcept { return data(); }
    [[nodiscard]] constexpr const_iterator end() const noexcept { return data() + size(); }
    [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return begin(); }
    [[nodiscard]] constexpr const_iterator cend() const noexcept { return end(); }
    [[nodiscard]] constexpr const_reverse_iterator rbegin() const noexcept {
        return const_reverse_iterator(end());
    }
    [[nodiscard]] constexpr const_reverse_iterator rend() const noexcept {
        return const_reverse_iterator(begin());
    }
    [[nodiscard]] constexpr const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    [[nodiscard]] constexpr const_reverse_iterator crend() const noexcept { return rend(); }

    // ---------- Capacity ----------
    // integral_constant works both as a value (fixed_string<5>::size) and as a call
    // (str.size()), matching the P3094 interface.
    static constexpr std::integral_constant<size_type, N> size{};
    static constexpr std::integral_constant<size_type, N> length{};
    static constexpr std::integral_constant<size_type, N> max_size{};
    static constexpr std::bool_constant<N == 0> empty{};

    // ---------- Element access ----------
    [[nodiscard]] constexpr const_reference operator[](size_type pos) const {
        detail::expects(pos < N);
        return data()[pos];
    }

    [[nodiscard]] constexpr const_reference at(size_type pos) const {
        if (pos >= N) {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
            detail::throw_out_of_range();
#else
            std::abort();  // exceptions are disabled: terminate instead of throwing
#endif
        }
        return data()[pos];
    }

    [[nodiscard]] constexpr const_reference front() const {
        detail::expects(N != 0);
        return data()[0];
    }
    [[nodiscard]] constexpr const_reference back() const {
        detail::expects(N != 0);
        return data()[N - 1];
    }

    // ---------- Modifiers ----------
    constexpr void swap(basic_fixed_string& other) noexcept {
        std::swap_ranges(data_, data_ + N, other.data_);
    }

    // ---------- String operations ----------
    [[nodiscard]] constexpr const_pointer c_str() const noexcept { return data_; }
    [[nodiscard]] constexpr const_pointer data() const noexcept { return data_; }

    [[nodiscard]] constexpr std::basic_string_view<CharT> view() const noexcept {
        return std::basic_string_view<CharT>(cbegin(), cend());
    }
    // Implicit conversion: a fixed_string can be passed anywhere a string_view is expected.
    constexpr operator std::basic_string_view<CharT>() const noexcept { return view(); }

    // Substring: both the offset and the length are template parameters; omitting Count
    // takes the rest of the string (an extension over P3094).
    template <size_type Pos = 0, size_type Count = N - Pos>
    FXSTR_NODISCARD("substr returns a new string; ignoring the result is pointless")
    constexpr basic_fixed_string<CharT, Count> substr() const noexcept {
        static_assert(Pos <= N, "substr offset is past the end of the string");
        static_assert(Pos + Count <= N, "substr range extends past the end of the string");
        CharT text[Count + 1]{};  // Count characters plus the trailing '\0'
        std::ranges::copy_n(data_ + Pos, static_cast<difference_type>(Count), text);
        return basic_fixed_string<CharT, Count>(text, text + Count);
    }

    // ---------- Searching ----------
    // These are extensions over P3094R6. Every one of them is a thin wrapper around the
    // equivalent std::basic_string_view operation, so they are constexpr and npos has the
    // same value as std::basic_string_view::npos.
    static constexpr size_type npos = static_cast<size_type>(-1);

    [[nodiscard]] constexpr bool starts_with(std::basic_string_view<CharT> prefix) const noexcept {
        return view().starts_with(prefix);
    }
    [[nodiscard]] constexpr bool starts_with(CharT ch) const noexcept {
        return view().starts_with(ch);
    }

    [[nodiscard]] constexpr bool ends_with(std::basic_string_view<CharT> suffix) const noexcept {
        return view().ends_with(suffix);
    }
    [[nodiscard]] constexpr bool ends_with(CharT ch) const noexcept { return view().ends_with(ch); }

    [[nodiscard]] constexpr bool contains(std::basic_string_view<CharT> needle) const noexcept {
        return view().find(needle) != npos;
    }
    [[nodiscard]] constexpr bool contains(CharT ch) const noexcept {
        return view().find(ch) != npos;
    }

    [[nodiscard]] constexpr size_type find(std::basic_string_view<CharT> needle,
                                           size_type pos = 0) const noexcept {
        return view().find(needle, pos);
    }
    [[nodiscard]] constexpr size_type find(CharT ch, size_type pos = 0) const noexcept {
        return view().find(ch, pos);
    }

    [[nodiscard]] constexpr size_type rfind(std::basic_string_view<CharT> needle,
                                            size_type pos = npos) const noexcept {
        return view().rfind(needle, pos);
    }
    [[nodiscard]] constexpr size_type rfind(CharT ch, size_type pos = npos) const noexcept {
        return view().rfind(ch, pos);
    }

    [[nodiscard]] constexpr int compare(std::basic_string_view<CharT> other) const noexcept {
        return view().compare(other);
    }

    // ---------- Concatenation: the result size is computed at compile time ----------
    template <std::size_t N2>
    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    constexpr friend basic_fixed_string<CharT, N + N2>
    operator+(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
        CharT text[N + N2 + 1]{};  // N + N2 characters plus the trailing '\0'
        std::ranges::copy(lhs, text);
        std::ranges::copy(rhs, text + N);
        return basic_fixed_string<CharT, N + N2>(text, text + N + N2);
    }

    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    constexpr friend basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string& lhs,
                                                                CharT rhs) noexcept {
        CharT text[N + 2]{};  // N + 1 characters plus the trailing '\0'
        std::ranges::copy(lhs, text);
        text[N] = rhs;
        return basic_fixed_string<CharT, N + 1>(text, text + N + 1);
    }

    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    constexpr friend basic_fixed_string<CharT, 1 + N>
    operator+(CharT lhs, const basic_fixed_string& rhs) noexcept {
        CharT text[1 + N + 1]{};  // 1 + N characters plus the trailing '\0'
        text[0] = lhs;
        std::ranges::copy(rhs, text + 1);
        return basic_fixed_string<CharT, 1 + N>(text, text + 1 + N);
    }

    // fixed_string + literal: the literal's extent determines the result size.
    template <std::size_t N2>
    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    consteval friend basic_fixed_string<CharT, N + N2 - 1>
    operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        CharT text[N + N2]{};  // N + N2 - 1 characters plus the trailing '\0'
        std::ranges::copy(lhs, text);
        std::ranges::copy_n(rhs, static_cast<difference_type>(N2 - 1), text + N);
        return basic_fixed_string<CharT, N + N2 - 1>(text, text + N + N2 - 1);
    }

    // literal + fixed_string
    template <std::size_t N1>
    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    consteval friend basic_fixed_string<CharT, N1 + N - 1>
    operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept {
        detail::expects(lhs[N1 - 1] == CharT{});
        CharT text[N1 + N]{};  // N1 + N - 1 characters plus the trailing '\0'
        std::ranges::copy_n(lhs, static_cast<difference_type>(N1 - 1), text);
        std::ranges::copy(rhs, text + N1 - 1);
        return basic_fixed_string<CharT, N1 + N - 1>(text, text + N1 + N - 1);
    }

    // ---------- Comparison ----------
    template <std::size_t N2>
    [[nodiscard]] friend constexpr bool
    operator==(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
        return lhs.view() == rhs.view();
    }
    template <std::size_t N2>
    [[nodiscard]] friend consteval bool operator==(const basic_fixed_string& lhs,
                                                   const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        return lhs.view() == std::basic_string_view<CharT>(rhs, N2 - 1);
    }

    template <std::size_t N2>
    [[nodiscard]] friend constexpr auto
    operator<=>(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
        return lhs.view() <=> rhs.view();
    }
    template <std::size_t N2>
    [[nodiscard]] friend consteval auto operator<=>(const basic_fixed_string& lhs,
                                                    const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        return lhs.view() <=> std::basic_string_view<CharT>(rhs, N2 - 1);
    }

    // ---------- Stream output ----------
    friend std::basic_ostream<CharT>& operator<<(std::basic_ostream<CharT>& os,
                                                 const basic_fixed_string& str) {
        return os << str.c_str();
    }
};

// ---------- Deduction guides ----------
template <typename CharT, std::same_as<CharT>... Rest>
basic_fixed_string(CharT, Rest...) -> basic_fixed_string<CharT, 1 + sizeof...(Rest)>;

template <typename CharT, std::size_t N>
basic_fixed_string(const CharT (&str)[N]) -> basic_fixed_string<CharT, N - 1>;

#if defined(__cpp_lib_containers_ranges)
template <typename CharT, std::size_t N>
basic_fixed_string(std::from_range_t, std::array<CharT, N>) -> basic_fixed_string<CharT, N>;
#endif

// ---------- Specialized algorithms ----------
template <typename CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept {
    lhs.swap(rhs);
}

// ---------- Compile-time hash ----------
// std::hash<fixed_string> is delegated to std::hash<string_view>, so hashes stay
// interchangeable with string_view keys. Standard-library hashes are usually not
// constexpr, so a separate FNV-1a function object covers constant evaluation
// (compile-time lookups, non-type template arguments).
namespace detail {

inline constexpr std::size_t fnv1a_basis = sizeof(std::size_t) == 8
                                             ? static_cast<std::size_t>(14695981039346656037ULL)
                                             : static_cast<std::size_t>(2166136261U);
inline constexpr std::size_t fnv1a_prime = sizeof(std::size_t) == 8
                                             ? static_cast<std::size_t>(1099511628211ULL)
                                             : static_cast<std::size_t>(16777619U);

template <typename CharT>
[[nodiscard]] constexpr std::size_t fnv1a(std::basic_string_view<CharT> text) noexcept {
    std::size_t result = fnv1a_basis;
    for (CharT ch : text) {
        result ^= static_cast<std::size_t>(ch);
        result *= fnv1a_prime;
    }
    return result;
}

}  // namespace detail

struct hash {
    template <typename CharT, std::size_t N>
    [[nodiscard]] constexpr std::size_t
    operator()(const basic_fixed_string<CharT, N>& str) const noexcept {
        return detail::fnv1a(str.view());
    }
    template <typename CharT, std::size_t N>
    [[nodiscard]] constexpr std::size_t operator()(const CharT (&text)[N]) const noexcept {
        return detail::fnv1a(std::basic_string_view<CharT>(text, N - 1));
    }
};

// ---------- Runtime factory ----------
// Builds fixed_string<N> from a string_view. The size must match exactly; truncation is
// not implied, because a silently shortened value is rarely what the caller wants.
template <std::size_t N, typename CharT = char>
[[nodiscard]] constexpr basic_fixed_string<CharT, N> to_fixed(std::basic_string_view<CharT> text) {
    detail::expects(text.size() == N);
    return basic_fixed_string<CharT, N>(text.begin(), text.end());
}

// Literal overload: deduction from a character array does not go through the
// string_view conversion, so the array form is spelled out separately.
template <std::size_t N, typename CharT, std::size_t M>
[[nodiscard]] constexpr basic_fixed_string<CharT, N> to_fixed(const CharT (&text)[M]) {
    static_assert(M == N + 1, "the literal must contain exactly N characters");
    return basic_fixed_string<CharT, N>(text, text + N);
}

// ---------- Common aliases ----------
template <std::size_t N>
using fixed_string = basic_fixed_string<char, N>;
template <std::size_t N>
using fixed_u8string = basic_fixed_string<char8_t, N>;
template <std::size_t N>
using fixed_u16string = basic_fixed_string<char16_t, N>;
template <std::size_t N>
using fixed_u32string = basic_fixed_string<char32_t, N>;
template <std::size_t N>
using fixed_wstring = basic_fixed_string<wchar_t, N>;

// ---------- Zero-overhead guarantees, proven at compile time ----------
static_assert(std::is_standard_layout_v<fixed_string<12>>);
static_assert(std::is_trivially_copyable_v<fixed_string<12>>,
              "fixed_string should be trivially copyable: memcpy and by-value returns are free");
static_assert(sizeof(fixed_string<12>) == 13,
              "only the 12 characters and the trailing '\\0' should occupy storage");

}  // namespace fxstr

// ---------- std::hash support ----------
template <typename CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>> : std::hash<std::basic_string_view<CharT>> {};

// ---------- std::formatter support ----------
#if defined(FXSTR_HAS_FORMAT)
template <typename CharT, std::size_t N>
struct std::formatter<fxstr::basic_fixed_string<CharT, N>, CharT>
    : std::formatter<std::basic_string_view<CharT>, CharT> {
    template <typename FormatContext>
    auto format(const fxstr::basic_fixed_string<CharT, N>& str, FormatContext& ctx) const {
        return std::formatter<std::basic_string_view<CharT>, CharT>::format(
            std::basic_string_view<CharT>(str), ctx);
    }
};
#endif

#undef FXSTR_NODISCARD
#undef FXSTR_HAS_FORMAT
