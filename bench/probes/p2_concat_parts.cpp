// p2: the same content as p1, built with one fxstr::concat call over PARTS_N parts.
// -DPARTS_N=<n> selects the number of parts.
#include <fixed_string.hpp>

#include <cstddef>
#include <utility>

#ifndef PARTS_N
#define PARTS_N 32
#endif

template <std::size_t>
constexpr auto part() {
    return fxstr::fixed_string{"x"};
}

template <std::size_t... I>
constexpr auto build(std::index_sequence<I...>) {
    return fxstr::concat(part<I>()...);
}

static_assert(build(std::make_index_sequence<PARTS_N>{}).size() == PARTS_N);

int main() {
    return static_cast<int>(build(std::make_index_sequence<PARTS_N>{}).size() % 2);
}
