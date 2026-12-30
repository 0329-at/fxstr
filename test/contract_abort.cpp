// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
// Contract test helper: the iterator constructor must terminate when the input length
// does not match N. The test driver runs this as a child process and accepts a non-zero
// exit. With FXSTR_NO_CHECKS the helper returns 77, which the driver treats as a skip.
#include <fixed_string.hpp>

#include <string>

int main(int argc, char** argv) {
#if defined(FXSTR_NO_CHECKS)
    (void)argc;
    (void)argv;
    return 77;
#else
    const std::string input = argc > 1 ? argv[1] : "abcd";
    const fxstr::fixed_string<3> text(input.begin(), input.end());
    (void)text;
    return 0;
#endif
}
