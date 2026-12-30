// SPDX-License-Identifier: LicenseRef-MITNC-1.1
// Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
// Copyright (c) 2026 0329-at
//
/// @file 03_runtime_dispatch.cpp
/// @brief Routes a runtime line protocol. Commands are exactly four bytes, so
///        fxstr::fixed_string<4> works as the lookup key without allocating.

#include <fixed_string.hpp>

#include <fmt/format.h>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>

namespace app {

using command = fxstr::fixed_string<4>;

constexpr command ping = "PING";
constexpr command size = "SIZE";
constexpr command quit = "QUIT";

struct route {
    std::string_view action;
    int status;
};

const std::unordered_map<command, route>& routes() {
    static const std::unordered_map<command, route> table{
        {ping, {"reply with pong", 200}},
        {size, {"report the payload size", 200}},
        {quit, {"close the session", 204}},
    };
    return table;
}

}  // namespace app

int main(int argc, char** argv) {
    const std::string_view line = argc > 1 ? argv[1] : "SIZE 4096";

    if (line.size() < 4) {
        fmt::println("malformed line: the command is four bytes");
        return 1;
    }

    // Read the command from a stream: the constructor accepts single-pass input
    // iterators and checks the length while copying.
    std::istringstream stream{std::string(line.substr(0, 4))};
    const app::command verb{std::istreambuf_iterator<char>(stream),
                            std::istreambuf_iterator<char>()};

    if (line.size() > 4 && line[4] != ' ') {
        fmt::println("malformed line: expected a space after the command");
        return 1;
    }
    const std::string_view argument = line.size() > 5 ? line.substr(5) : std::string_view{};

    const auto& table = app::routes();
    if (const auto it = table.find(verb); it == table.end()) {
        fmt::println("unknown command: {}", verb.view());
        return 1;
    } else {
        fmt::println("{:<6} -> {:<28} status {} argument \"{}\"", verb.view(), it->second.action,
                     it->second.status, argument);
    }
}
