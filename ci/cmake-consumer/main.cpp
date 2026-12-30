// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
// A minimal consumer of an installed fxstr package, built in CI to prove that
// find_package(fxstr CONFIG) works end to end.
#include <fixed_string.hpp>

#include <cstdio>

template <fxstr::fixed_string Command>
consteval int exit_code() {
    return Command == "ok" ? 0 : 1;
}

int main() {
    static_assert(exit_code<"ok">() == 0);
    static_assert(exit_code<"fail">() == 1);

    constexpr fxstr::fixed_string greeting = "hello, fxstr";
    std::printf("%s\n", greeting.c_str());
    return 0;
}
