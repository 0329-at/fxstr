// Checks that the class exposes exactly what P3094R6 specifies: the member types, the
// static capacity members, the constructors, and the operations with their signatures.
// Most checks are static_asserts so that a deviation breaks the build, not a test run.

#include <fixed_string.hpp>
#include <gtest/gtest.h>

#include <array>
#include <compare>
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

namespace {

using text = fxstr::fixed_string<5>;
using wide = fxstr::fixed_wstring<2>;

// 10.4.3.3.1 [fixed.string.general]: member types.
static_assert(std::is_same_v<text::value_type, char>);
static_assert(std::is_same_v<text::pointer, char*>);
static_assert(std::is_same_v<text::const_pointer, const char*>);
static_assert(std::is_same_v<text::reference, char&>);
static_assert(std::is_same_v<text::const_reference, const char&>);
static_assert(std::is_same_v<text::const_iterator, const char*>);
static_assert(std::is_same_v<text::iterator, text::const_iterator>);
static_assert(std::is_same_v<text::const_reverse_iterator, std::reverse_iterator<const char*>>);
static_assert(std::is_same_v<text::reverse_iterator, text::const_reverse_iterator>);
static_assert(std::is_same_v<text::size_type, std::size_t>);
static_assert(std::is_same_v<text::difference_type, std::ptrdiff_t>);

// Capacity members are integral constants: they work as values and as calls.
static_assert(std::remove_cv_t<decltype(text::size)>::value == 5);
static_assert(std::remove_cv_t<decltype(text::length)>::value == 5);
static_assert(std::remove_cv_t<decltype(text::max_size)>::value == 5);
static_assert(std::remove_cv_t<decltype(fxstr::fixed_string<0>::empty)>::value);
static_assert(!std::remove_cv_t<decltype(text::empty)>::value);

// The proposal specifies no default constructor.
static_assert(!std::is_default_constructible_v<text>);

// Structural type: public data member, all members public, no virtual functions.
static_assert(std::is_standard_layout_v<text>);
static_assert(std::is_trivially_copyable_v<text>);
static_assert(sizeof(text) == 6);

template <fxstr::fixed_string Name>
struct symbol {
    static constexpr auto value = Name;
};

static_assert(symbol<"abc">::value.size() == 3);
static_assert(symbol<"abc">::value.view() == "abc");

// Constructors: the per-character form is explicit, the literal form is not.
static_assert(std::is_convertible_v<const char (&)[6], text>);
static_assert(!std::is_constructible_v<text, char, char>);  // arity must equal N

// The view operations return string_view and convert implicitly.
static_assert(
    std::is_same_v<decltype(std::declval<const text&>().view()), std::basic_string_view<char>>);
static_assert(std::is_convertible_v<text, std::basic_string_view<char>>);
static_assert(std::is_same_v<decltype(std::declval<const text&>().c_str()), const char*>);
static_assert(std::is_same_v<decltype(std::declval<const text&>().data()), const char*>);

// Comparisons use the three-way result type of basic_string_view.
static_assert(std::is_same_v<decltype(std::declval<const text&>() <=> std::declval<const text&>()),
                             std::strong_ordering>);

// The first and last elements are the characters, and data()[N] is the terminator.
TEST(Spec, StorageIsCharactersFollowedByATerminator) {
    constexpr text value = "hello";
    EXPECT_EQ(value.data()[0], 'h');
    EXPECT_EQ(value.data()[4], 'o');
    EXPECT_EQ(value.data()[5], '\0');
    EXPECT_EQ(value.size(), 5u);
    EXPECT_EQ(value.c_str(), value.data());
}

TEST(Spec, ViewCoversTheCharactersWithoutTheTerminator) {
    constexpr text value = "hello";
    const std::basic_string_view<char> view = value;
    EXPECT_EQ(view, "hello");
    EXPECT_EQ(view.size(), 5u);
}

TEST(Spec, WideCharactersUseTheSameInterface) {
    constexpr wide value = L"ab";
    EXPECT_EQ(value.view(), L"ab");
    EXPECT_EQ(value.data()[2], L'\0');
}

TEST(Spec, HashMatchesStringView) {
    constexpr text value = "hello";
    EXPECT_EQ(std::hash<text>{}(value), std::hash<std::basic_string_view<char>>{}(value.view()));
}

#if defined(__cpp_lib_containers_ranges)
TEST(Spec, FromRangeAcceptsASizedRange) {
    const fxstr::fixed_string<3> value(std::from_range, std::array<char, 3>{'a', 'b', 'c'});
    EXPECT_EQ(value.view(), "abc");
}
#endif

}  // namespace
