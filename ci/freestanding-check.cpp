// Built with -ffreestanding: the class must work without <ostream>, <stdexcept> or
// <format>, and at() must be deleted exactly as the proposal's "freestanding-deleted"
// note requires. Run by the freestanding CI job; not part of the gtest suite.

#include <fixed_string.hpp>

#include <cstddef>
#include <string_view>
#include <type_traits>

namespace {

using text = fxstr::fixed_string<3>;

constexpr text value = "abc";
static_assert(value.size() == 3);
static_assert(value.view() == "abc");
static_assert(value.substr<1>() == "bc");
static_assert(value.starts_with("ab"));
static_assert(value.find('b') == 1);

// at() is deleted in a freestanding implementation.
template <typename T>
concept has_at = requires(const T& str) { str.at(0); };
static_assert(!has_at<text>);

}  // namespace
