// p3: a chain of substr<1>() calls, one character dropped per step.
// -DSUB_N=<n> selects the number of steps.
#include <fixed_string.hpp>

#ifndef SUB_N
#define SUB_N 16
#endif

template <fxstr::fixed_string S, int I>
struct shrink {
    static constexpr auto value = shrink<S, I - 1>::value.template substr<1>();
};

template <fxstr::fixed_string S>
struct shrink<S, 0> {
    static constexpr auto value = S;
};

constexpr fxstr::fixed_string<64> big =
    "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ12";

static_assert(shrink<big, SUB_N>::value.size() == 64 - SUB_N);

int main() { return static_cast<int>(shrink<big, SUB_N>::value.size() % 2); }
