// p1: a chain of operator+ concatenations, one character per step.
// -DCHAIN_N=<n> selects the chain length.
#include <fixed_string.hpp>

#ifndef CHAIN_N
#define CHAIN_N 32
#endif

template <int I>
struct chain {
    static constexpr auto value = chain<I - 1>::value + fxstr::fixed_string{"x"};
};

template <>
struct chain<0> {
    static constexpr fxstr::fixed_string<0> value = "";
};

static_assert(chain<CHAIN_N>::value.size() == CHAIN_N);

int main() { return static_cast<int>(chain<CHAIN_N>::value.size() % 2); }
