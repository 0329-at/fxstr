// SPDX-License-Identifier: MIT
// Copyright (c) 2026 0329-at
//
// fixed_string.hpp —— 参考 P3094R6 实现的零依赖编译期定长字符串（仅头文件库）
//
// 与 P3094R6 <fixed_string> 的差异（有意为之）：
//   * 字面量构造、字面量比较、字面量拼接用 constexpr 而不是 consteval：
//     字面量天然在编译期求值，同时让运行期变量也能和字面量比较/拼接；
//   * 额外提供 substr<Pos, Count>()（P3094 没有，编译期定长的子串才方便）；
//   * from_range 构造与 std::formatter 特化用特性测试宏守护，兼容 C++20/23 编译器。
#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <iterator>
#include <ostream>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

// C++26 才支持「带理由」的 [[nodiscard(msg)]]；更早的标准退化成普通的 [[nodiscard]]。
#if __cplusplus > 202302L
#define FXSTR_NODISCARD(message) [[nodiscard(message)]]
#else
#define FXSTR_NODISCARD(message) [[nodiscard]]
#endif

namespace fxstr {

namespace detail {

// 契约检查：常量求值时直接让编译失败；运行期 Debug 触发断言，Release（NDEBUG）也立即终止。
constexpr void expects(bool condition) {
    if (condition)
        return;
    if (std::is_constant_evaluated()) {
        throw "fixed_string: precondition violated";  // 常量求值走到这里 = 编译错误
    }
    assert(condition);
    std::abort();
}

}  // namespace detail

/**
 * @brief 编译期定长字符串
 *
 * 满足 P3094R6 对 std::basic_fixed_string 的要求：structural type（可以当非类型模板参数）、
 * 不可变、连续存储、[data(), data() + size()] 之后紧跟一个值初始化的 '\0'。
 *
 * @tparam CharT 字符类型
 * @tparam N 字符个数（不含结尾的 '\0'）
 */
template <typename CharT, std::size_t N>
class basic_fixed_string {
public:
    // 数据成员必须 public：这样整个类型才是 structural type，才能当非类型模板参数
    CharT data_[N + 1] = {};

    // C++26 的 = delete("理由")：让「给固定字符串单独申请堆内存」直接编译失败，
    // 并把原因打在编译错误里。字符本来就存在对象内部，堆分配纯属多余。
    // 注意只删普通 new：placement new 要留着，容器才能把 fixed_string 放进自己的存储里。
#if __cplusplus > 202302L
    void* operator new(std::size_t) = delete ("fixed_string 的字符已经存在对象里，不需要堆内存");
    void* operator new[](std::size_t) = delete ("fixed_string 的字符已经存在对象里，不需要堆内存");
#else
    void* operator new(std::size_t) = delete;
    void* operator new[](std::size_t) = delete;
#endif

    // ---------- 类型别名 ----------
    using value_type = CharT;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using reference = value_type&;
    using const_reference = const value_type&;
    using const_iterator = const value_type*;
    using iterator = const_iterator;  // 不可变，iterator 与 const_iterator 是同一个类型
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
    using reverse_iterator = const_reverse_iterator;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;

    // ---------- 构造与赋值 ----------
    // 逐个字符构造：basic_fixed_string<'a', 'b', 'c'>
    template <std::same_as<CharT>... Chars>
        requires(sizeof...(Chars) == N) && (... && !std::is_pointer_v<Chars>)
    constexpr explicit basic_fixed_string(Chars... chars) noexcept : data_{chars..., CharT{}} {}

    // 从字符数组构造：数组长度必须刚好是 N + 1（最后一个是 '\0'）。
    // 写成 constexpr 而不是 consteval：字面量天然在编译期求值，运行期的数组也能构造。
    constexpr basic_fixed_string(const CharT (&txt)[N + 1]) noexcept {
        detail::expects(txt[N] == CharT{});
        for (std::size_t i = 0; i < N; ++i) {
            data_[i] = txt[i];
        }
    }

    // 从迭代器区间构造
    template <std::input_iterator It, std::sentinel_for<It> S>
        requires std::same_as<std::iter_value_t<It>, CharT>
    constexpr basic_fixed_string(It begin, S end) {
        detail::expects(std::distance(begin, end) == static_cast<difference_type>(N));
        for (auto it = data_; begin != end; ++begin, ++it) {
            *it = *begin;
        }
    }

    // 从范围构造（C++23 from_range；标准库没提供 from_range_t 时不声明）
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

    // ---------- 迭代器 ----------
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

    // ---------- 容量：integral_constant 既能当值又能当函数调用 ----------
    static constexpr std::integral_constant<size_type, N> size{};
    static constexpr std::integral_constant<size_type, N> length{};
    static constexpr std::integral_constant<size_type, N> max_size{};
    static constexpr std::bool_constant<N == 0> empty{};

    // ---------- 元素访问 ----------
    [[nodiscard]] constexpr const_reference operator[](size_type pos) const {
        detail::expects(pos < N);
        return data()[pos];
    }

    [[nodiscard]] constexpr const_reference at(size_type pos) const {
        if (pos >= N) {
            throw std::out_of_range("basic_fixed_string::at");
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

    // ---------- 修改 ----------
    constexpr void swap(basic_fixed_string& other) noexcept {
        std::swap_ranges(data_, data_ + N, other.data_);
    }

    // ---------- 字符串操作 ----------
    [[nodiscard]] constexpr const_pointer c_str() const noexcept { return data_; }
    [[nodiscard]] constexpr const_pointer data() const noexcept { return data_; }

    [[nodiscard]] constexpr std::basic_string_view<CharT> view() const noexcept {
        return std::basic_string_view<CharT>(cbegin(), cend());
    }
    // 隐式转换：fixed_string 可以直接传给任何要 string_view 的地方
    constexpr operator std::basic_string_view<CharT>() const noexcept { return view(); }

    // 子串：起点与长度都是模板参数，省略 Count 时一直取到末尾（P3094 之外的扩展）。
    // 结果先写进一个多留一位 '\0' 的局部数组，再用数组构造返回：既避开把「刚好长度的数组」
    // 的 one-past 指针交给迭代器构造（clang 常量求值器不接受），也让数组自己负责结尾的 '\0'。
    template <size_type Pos = 0, size_type Count = N - Pos>
    FXSTR_NODISCARD("substr 返回的是新字符串，丢弃它就没有意义")
    constexpr basic_fixed_string<CharT, Count> substr() const noexcept {
        static_assert(Pos <= N, "substr 的起点超出字符串长度");
        static_assert(Pos + Count <= N, "substr 的区间超出字符串长度");
        CharT text[Count + 1]{};  // Count 个字符 + 结尾的 '\0'
        std::ranges::copy_n(data_ + Pos, static_cast<difference_type>(Count), text);
        return basic_fixed_string<CharT, Count>(text);
    }

    // ---------- 拼接：结果长度在编译期算出 ----------
    template <std::size_t N2>
    FXSTR_NODISCARD("拼接结果是新字符串，忽略它就没有意义")
    constexpr friend basic_fixed_string<CharT, N + N2>
    operator+(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
        CharT text[N + N2 + 1]{};  // N + N2 个字符 + 结尾的 '\0'
        std::ranges::copy(lhs, text);
        std::ranges::copy(rhs, text + N);
        return basic_fixed_string<CharT, N + N2>(text);
    }

    FXSTR_NODISCARD("拼接结果是新字符串，忽略它就没有意义")
    constexpr friend basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string& lhs,
                                                                CharT rhs) noexcept {
        CharT text[N + 2]{};  // N + 1 个字符 + 结尾的 '\0'
        std::ranges::copy(lhs, text);
        text[N] = rhs;
        return basic_fixed_string<CharT, N + 1>(text);
    }

    FXSTR_NODISCARD("拼接结果是新字符串，忽略它就没有意义")
    constexpr friend basic_fixed_string<CharT, 1 + N>
    operator+(CharT lhs, const basic_fixed_string& rhs) noexcept {
        CharT text[1 + N + 1]{};  // 1 + N 个字符 + 结尾的 '\0'
        text[0] = lhs;
        std::ranges::copy(rhs, text + 1);
        return basic_fixed_string<CharT, 1 + N>(text);
    }

    // fixed_string + 字面量：长度由字面量类型决定
    template <std::size_t N2>
    FXSTR_NODISCARD("拼接结果是新字符串，忽略它就没有意义")
    constexpr friend basic_fixed_string<CharT, N + N2 - 1>
    operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        CharT text[N + N2]{};  // N + N2 - 1 个字符 + 结尾的 '\0'
        std::ranges::copy(lhs, text);
        std::ranges::copy_n(rhs, static_cast<difference_type>(N2 - 1), text + N);
        return basic_fixed_string<CharT, N + N2 - 1>(text);
    }

    // 字面量 + fixed_string
    template <std::size_t N1>
    FXSTR_NODISCARD("拼接结果是新字符串，忽略它就没有意义")
    constexpr friend basic_fixed_string<CharT, N1 + N - 1>
    operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept {
        detail::expects(lhs[N1 - 1] == CharT{});
        CharT text[N1 + N]{};  // N1 + N - 1 个字符 + 结尾的 '\0'
        std::ranges::copy_n(lhs, static_cast<difference_type>(N1 - 1), text);
        std::ranges::copy(rhs, text + N1 - 1);
        return basic_fixed_string<CharT, N1 + N - 1>(text);
    }

    // ---------- 比较 ----------
    template <std::size_t N2>
    [[nodiscard]] friend constexpr bool
    operator==(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
        return lhs.view() == rhs.view();
    }
    template <std::size_t N2>
    [[nodiscard]] friend constexpr bool operator==(const basic_fixed_string& lhs,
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
    [[nodiscard]] friend constexpr auto operator<=>(const basic_fixed_string& lhs,
                                                    const CharT (&rhs)[N2]) noexcept {
        detail::expects(rhs[N2 - 1] == CharT{});
        return lhs.view() <=> std::basic_string_view<CharT>(rhs, N2 - 1);
    }

    // ---------- 流输出 ----------
    friend std::basic_ostream<CharT>& operator<<(std::basic_ostream<CharT>& os,
                                                 const basic_fixed_string& str) {
        return os << str.c_str();
    }
};

// ---------- 推导指引 ----------
template <typename CharT, std::same_as<CharT>... Rest>
basic_fixed_string(CharT, Rest...) -> basic_fixed_string<CharT, 1 + sizeof...(Rest)>;

template <typename CharT, std::size_t N>
basic_fixed_string(const CharT (&str)[N]) -> basic_fixed_string<CharT, N - 1>;

#if defined(__cpp_lib_containers_ranges)
template <typename CharT, std::size_t N>
basic_fixed_string(std::from_range_t, std::array<CharT, N>) -> basic_fixed_string<CharT, N>;
#endif

// ---------- 特化算法 ----------
template <typename CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept {
    lhs.swap(rhs);
}

// ---------- 常用别名 ----------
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

// ---------- 零开销的事实，编译期就能证明 ----------
static_assert(std::is_standard_layout_v<fixed_string<12>>);
static_assert(std::is_trivially_copyable_v<fixed_string<12>>,
              "fixed_string 应当可以按位复制：能直接 memcpy、按值返回不产生额外开销");
static_assert(sizeof(fixed_string<12>) == 13, "除了 12 个字符和结尾的 '\\0'，不应有任何额外开销");

}  // namespace fxstr

// ---------- hash 支持 ----------
template <typename CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>> : std::hash<std::basic_string_view<CharT>> {};

// ---------- 格式化支持 ----------
#if defined(__cpp_lib_format)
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
