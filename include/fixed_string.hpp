// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// fixed_string.hpp -- a zero-dependency, header-only fixed-capacity string for C++20.
//
// The interface follows the P3094R6 proposal. The extensions are substr<Pos, Count>(),
// fxstr::concat() and the searching helpers (starts_with, ends_with, contains, find, rfind,
// compare).
// from_range construction and the std::formatter specialization are guarded by feature-test
// macros, so the header also builds with C++20 standard libraries that ship less than C++23.
// Stream output and the std::out_of_range path of at() are hosted-only: a freestanding build
// gets the rest of the class without <ostream> or <stdexcept>.
// Literal construction, comparison and concatenation are consteval, exactly as the
// proposal specifies.
#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>

// The stream overload and at()'s std::out_of_range path are hosted features. In a
// freestanding build the header declares neither, so the rest of the class is usable
// without <ostream> or <stdexcept> (as in the P3094R6 freestanding requirements).
#if __STDC_HOSTED__
#include <ostream>
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
#include <stdexcept>
#define FXSTR_HAS_OUT_OF_RANGE 1
#endif
#endif

// <format> is optional: with a C++20 toolchain that does not ship it yet, the header
// still provides everything else; only the std::formatter specialization is dropped.
// A freestanding build skips it as well: the formatter is a hosted facility.
#if __STDC_HOSTED__ && defined(__has_include)
#if __has_include(<format>)
#include <format>
#define FXSTR_HAS_FORMAT 1
#endif
#elif __STDC_HOSTED__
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

// Forward declaration: detail::fixed_string_access names the class in its member
// declarations, which appear before the class definition.
template <typename CharT, std::size_t N>
class basic_fixed_string;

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
#if defined(FXSTR_HAS_OUT_OF_RANGE)
[[noreturn]] inline void throw_out_of_range() { throw std::out_of_range("basic_fixed_string::at"); }
#endif

// A false value that only fails when the enclosing template is instantiated. Used to
// turn a misuse into one readable static_assert instead of a page of overload notes.
template <typename>
inline constexpr bool dependent_false = false;

// Size of a range type when it is encoded in the type itself. Ranges without a static
// size report `unknown`, so only statically known mismatches fail the assertion in the
// from_range constructor; everything else is still checked while copying.
inline constexpr std::size_t static_range_size_unknown = static_cast<std::size_t>(-1);

template <typename Range>
inline constexpr std::size_t static_range_size = static_range_size_unknown;

template <typename CharT, std::size_t M>
inline constexpr std::size_t static_range_size<std::array<CharT, M>> = M;

// Tag for the single-pass construction path shared by operator+, substr() and
// fxstr::concat(): every part is copied straight into data_, with no temporary buffer
// and no per-character contract check (the lengths are compile-time constants).
struct concat_tag {};

// Builds a basic_fixed_string through the private single-pass constructors.
//
// Every specialization befriends this struct, so operator+, substr() and
// fxstr::concat can reach those constructors without relying on friendship between
// specializations: a friend function of one specialization is not a friend of
// another, and MSVC enforces that (error C2248) where GCC and Clang do not.
//
// The members are declared here and defined after the class, which needs to be
// complete for the constructor call.
struct fixed_string_access {
    template <typename CharT, std::size_t N, typename... Parts>
    static constexpr basic_fixed_string<CharT, N> make(const Parts&... parts) noexcept;

    template <typename CharT, std::size_t N>
    static constexpr basic_fixed_string<CharT, N> make_from(const CharT* first,
                                                            std::size_t count) noexcept;
};

// Describes one operand of the single-pass construction: its character type, its
// length and where its characters are. Only the three supported operand kinds are
// specialized (after the class); anything else is rejected by concat_part_like.
template <typename T>
struct concat_part;

template <typename T>
concept concat_part_like = requires { typename concat_part<T>::char_type; };

// The character types fxstr supports: char, wchar_t, char8_t (when the compiler provides
// it), char16_t and char32_t. Listed once so every constraint agrees on the set.
template <typename CharT>
concept supported_char = std::same_as<CharT, char> || std::same_as<CharT, wchar_t>
#if defined(__cpp_char8_t)
                      || std::same_as<CharT, char8_t>
#endif
                      || std::same_as<CharT, char16_t> || std::same_as<CharT, char32_t>;

}  // namespace detail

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

    // From an iterator/sentinel pair. The count is verified while copying, so single-pass
    // input iterators are accepted and the input is traversed only once.
    template <std::input_iterator It, std::sentinel_for<It> S>
        requires std::same_as<std::iter_value_t<It>, CharT>
    constexpr basic_fixed_string(It begin, S end) {
        auto out = data_;
        for (; begin != end; ++begin) {
            detail::expects(out != data_ + N);
            *out++ = *begin;
        }
        detail::expects(out == data_ + N);
    }

    // From a range (C++23 std::from_range; not declared when the library lacks it).
    // Any input range is accepted, sized or not: the count is checked while copying.
#if defined(__cpp_lib_containers_ranges)
    template <std::ranges::input_range R>
        requires std::same_as<std::ranges::range_value_t<R>, CharT>
    constexpr basic_fixed_string(std::from_range_t, R&& range) {
        // A std::array carries its size in the type, so a mismatch is reported as a
        // readable compile error instead of a runtime contract failure.
        static constexpr std::size_t known_size = detail::static_range_size<std::remove_cvref_t<R>>;
        static_assert(known_size == detail::static_range_size_unknown || known_size == N,
                      "fxstr: the source array has a different size than the fixed_string");
        auto out = data_;
        for (auto&& value : std::forward<R>(range)) {
            detail::expects(out != data_ + N);
            *out++ = value;
        }
        detail::expects(out == data_ + N);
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

#if __STDC_HOSTED__
    [[nodiscard]] constexpr const_reference at(size_type pos) const {
        if (pos >= N) {
#if defined(FXSTR_HAS_OUT_OF_RANGE)
            detail::throw_out_of_range();
#else
            std::abort();  // exceptions disabled: terminate instead of throwing
#endif
        }
        return data()[pos];
    }
#else
    // freestanding-deleted, as in P3094R6: at() reports std::out_of_range, and
    // <stdexcept> is not available in a freestanding implementation.
    constexpr const_reference at(size_type) const = delete;
#endif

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
        return detail::fixed_string_access::make_from<CharT, Count>(data_ + Pos, Count);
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
        return detail::fixed_string_access::make<CharT, N + N2>(lhs, rhs);
    }

    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    constexpr friend basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string& lhs,
                                                                CharT rhs) noexcept {
        return detail::fixed_string_access::make<CharT, N + 1>(lhs, rhs);
    }

    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    constexpr friend basic_fixed_string<CharT, 1 + N>
    operator+(CharT lhs, const basic_fixed_string& rhs) noexcept {
        return detail::fixed_string_access::make<CharT, 1 + N>(lhs, rhs);
    }

    // fixed_string + literal: the literal's extent determines the result size.
    template <std::size_t N2>
    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    consteval friend basic_fixed_string<CharT, N + N2 - 1>
    operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        return detail::fixed_string_access::make<CharT, N + N2 - 1>(lhs, rhs);
    }

    // literal + fixed_string
    template <std::size_t N1>
    FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
    consteval friend basic_fixed_string<CharT, N1 + N - 1>
    operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept {
        detail::expects(lhs[N1 - 1] == CharT{});
        return detail::fixed_string_access::make<CharT, N1 + N - 1>(lhs, rhs);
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
#if __STDC_HOSTED__
    friend std::basic_ostream<CharT>& operator<<(std::basic_ostream<CharT>& os,
                                                 const basic_fixed_string& str) {
        // The standard library defines character streams only for char and wchar_t; the
        // assertion keeps the diagnostic to one line instead of a list of overloads.
        static_assert(std::same_as<CharT, char> || std::same_as<CharT, wchar_t>,
                      "fxstr: no standard character stream exists for this character type; "
                      "convert the string to std::string or std::wstring first");
        return os << str.c_str();
    }

#if defined(__cpp_char8_t)
    template <typename C = CharT>
        requires(std::same_as<C, char8_t> || std::same_as<C, char16_t> || std::same_as<C, char32_t>)
#else
    template <typename C = CharT>
        requires(std::same_as<C, char16_t> || std::same_as<C, char32_t>)
#endif
    friend std::basic_ostream<char>& operator<<(std::basic_ostream<char>& os,
                                                const basic_fixed_string&) {
        // There is no basic_ostream<char8_t>, <char16_t> or <char32_t>, so the overload
        // above can never match a wide string written to std::cout. Matching std::ostream
        // here replaces the list of candidate operators with a single diagnostic.
        static_assert(
            detail::dependent_false<C>,
            "fxstr: there is no standard character stream for char8_t, char16_t or "
            "char32_t; convert the string with std::string(str.begin(), str.end()) first");
        return os;
    }
#endif

private:
    // The single-pass constructors below are reached only through
    // detail::fixed_string_access, which every specialization befriends.
    friend struct detail::fixed_string_access;

    // Single-pass construction over a pack of parts. The caller guarantees that the
    // part lengths add up to N; the static_assert keeps that honest.
    template <typename... Parts>
        requires(detail::concat_part_like<Parts> && ...)
    constexpr explicit basic_fixed_string(detail::concat_tag, const Parts&... parts) noexcept
        : data_{} {
        static_assert((detail::concat_part<Parts>::length + ... + 0) == N,
                      "fxstr: the parts do not add up to the length of the fixed_string");
        CharT* out = data_;
        (append_part(out, parts), ...);
        *out = CharT{};
    }

    // The same path for a contiguous source of known length, used by substr().
    constexpr explicit basic_fixed_string(detail::concat_tag, const CharT* first,
                                          std::size_t count) noexcept
        : data_{} {
        for (std::size_t i = 0; i < count; ++i) {
            data_[i] = first[i];
        }
        data_[count] = CharT{};
    }

    template <typename Part>
    constexpr void append_part(CharT*& out, const Part& part) noexcept {
        using trait = detail::concat_part<Part>;
        const CharT* first = trait::data(part);
        for (std::size_t i = 0; i < trait::length; ++i) {
            *out++ = first[i];
        }
    }
};

namespace detail {

template <typename CharT, std::size_t N>
struct concat_part<basic_fixed_string<CharT, N>> {
    using char_type = CharT;
    static constexpr std::size_t length = N;
    static constexpr const CharT* data(const basic_fixed_string<CharT, N>& part) noexcept {
        return part.data();
    }
};

template <typename CharT, std::size_t M>
struct concat_part<CharT[M]> {
    using char_type = CharT;
    static constexpr std::size_t length = M - 1;
    static constexpr const CharT* data(const CharT (&part)[M]) noexcept { return part; }
};

// A single character. The constraint keeps the specialization more specialized than the
// primary template and limits it to the character types fxstr supports.
template <typename CharT>
    requires supported_char<CharT>
struct concat_part<CharT> {
    using char_type = CharT;
    static constexpr std::size_t length = 1;
    static constexpr const CharT* data(const CharT& part) noexcept { return &part; }
};

template <typename... Parts>
struct first_part_char;

template <typename First, typename... Rest>
struct first_part_char<First, Rest...> {
    using type = typename concat_part<First>::char_type;
};

// Every part must be one of the three operand kinds, use a supported character type and
// share that one character type. Only fxstr::concat uses this concept; operator+ and
// substr() keep their own signatures, so existing non-character instantiations still build.
template <typename... Parts>
concept concat_parts_ok = (sizeof...(Parts) > 0) && (concat_part_like<Parts> && ...) &&
                          (supported_char<typename concat_part<Parts>::char_type> && ...) &&
                          (std::same_as<typename concat_part<Parts>::char_type,
                                        typename first_part_char<Parts...>::type> &&
                           ...);

template <typename... Parts>
inline constexpr bool concat_has_literal = (std::is_array_v<Parts> || ...);

// A character array must end with the terminator; the consteval overload turns a
// violation into a compile error.
template <typename Part>
constexpr void check_terminator(const Part& part) {
    if constexpr (std::is_array_v<Part>) {
        expects(part[std::extent_v<Part> - 1] == typename concat_part<Part>::char_type{});
    }
}

template <typename CharT, std::size_t N, typename... Parts>
constexpr basic_fixed_string<CharT, N> fixed_string_access::make(const Parts&... parts) noexcept {
    return basic_fixed_string<CharT, N>(concat_tag{}, parts...);
}

template <typename CharT, std::size_t N>
constexpr basic_fixed_string<CharT, N> fixed_string_access::make_from(const CharT* first,
                                                                      std::size_t count) noexcept {
    return basic_fixed_string<CharT, N>(concat_tag{}, first, count);
}

}  // namespace detail

// ---------- Deduction guides ----------
template <typename CharT, std::same_as<CharT>... Rest>
basic_fixed_string(CharT, Rest...) -> basic_fixed_string<CharT, 1 + sizeof...(Rest)>;

template <typename CharT, std::size_t N>
basic_fixed_string(const CharT (&str)[N]) -> basic_fixed_string<CharT, N - 1>;

#if defined(__cpp_lib_containers_ranges)
template <typename CharT, std::size_t N>
basic_fixed_string(std::from_range_t, std::array<CharT, N>) -> basic_fixed_string<CharT, N>;
#endif

// ---------- Variadic concatenation: one pass over all parts ----------

// Parts are fixed_strings or single characters of a supported character type: usable at
// runtime.
template <typename... Parts>
    requires detail::concat_parts_ok<Parts...> && (!detail::concat_has_literal<Parts...>)
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept {
    using char_type = typename detail::first_part_char<Parts...>::type;
    constexpr std::size_t total = (detail::concat_part<Parts>::length + ... + 0);
    return detail::fixed_string_access::make<char_type, total>(parts...);
}

// At least one part is a character array: consteval, like the literal overloads of
// operator+. The terminator of every array part is checked while compiling.
template <typename... Parts>
    requires detail::concat_parts_ok<Parts...> && detail::concat_has_literal<Parts...>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept {
    using char_type = typename detail::first_part_char<Parts...>::type;
    constexpr std::size_t total = (detail::concat_part<Parts>::length + ... + 0);
    (detail::check_terminator(parts), ...);
    return detail::fixed_string_access::make<char_type, total>(parts...);
}

// ---------- Specialized algorithms ----------
template <typename CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept {
    lhs.swap(rhs);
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
#undef FXSTR_HAS_OUT_OF_RANGE
