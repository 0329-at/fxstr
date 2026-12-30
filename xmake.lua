-- SPDX-License-Identifier: LicenseRef-MITNC-1.1
-- Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
-- Copyright (c) 2026 0329-at
-- fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
set_project("fxstr")
set_version("1.2.0")

add_rules("mode.debug", "mode.release")

-- Machine-specific toolchain settings (SDK path, toolchain, platform) do not belong in a
-- tracked file, and forcing them here would break CI on other platforms. They are read from
-- the environment instead, so a developer can point xmake at a local SDK without touching
-- this file:  FXSTR_XMAKE_SDK, FXSTR_XMAKE_TOOLCHAIN, FXSTR_XMAKE_PLAT.
-- With none of them set, xmake detects the toolchain as usual (and CI passes --toolchain).
local local_sdk = os.getenv("FXSTR_XMAKE_SDK")
if local_sdk then
    set_config("sdk", local_sdk)
end
local local_toolchain = os.getenv("FXSTR_XMAKE_TOOLCHAIN")
if local_toolchain then
    set_toolchains(local_toolchain)
end
local local_plat = os.getenv("FXSTR_XMAKE_PLAT")
if local_plat then
    set_plat(local_plat)
end

-- Keep compile_commands.json up to date for clangd/clice.
add_rules("plugin.compile_commands.autoupdate")

set_warnings("all", "everything")
set_languages("c++20")

-- Optional development dependencies of the test and example targets: GoogleTest for the
-- suite and fmt for the example output (so the examples build without <format>). Both come
-- from xmake-repo, or from a local directory listed in pkg_searchdirs.
add_requires("gtest 1.17.0", {optional = true})
add_requires("fmt 12.2.1", {optional = true})

-- The library requires C++20 and alias-template CTAD (P1814R0), which is what lets
-- `fxstr::fixed_string name = "abc";` deduce the length. The probe fails the configure step
-- with a readable message when either is missing.
local cxx20_probe = [[
#include <concepts>
#include <cstddef>

template <typename CharT, std::size_t N>
struct probe_string {
    CharT data[N + 1]{};

    constexpr probe_string(const CharT (&text)[N + 1]) {
        for (std::size_t i = 0; i < N; ++i) {
            data[i] = text[i];
        }
    }
};

template <typename CharT, std::size_t N>
probe_string(const CharT (&)[N]) -> probe_string<CharT, N - 1>;

template <std::size_t N>
using probe_alias = probe_string<char, N>;

template <std::integral T>
constexpr T identity(T value) { return value; }

int main() {
#if defined(_MSVC_LANG)
    // MSVC reports C++20 through _MSVC_LANG unless /Zc:__cplusplus is enabled.
    static_assert(_MSVC_LANG >= 202002L);
#else
    static_assert(__cplusplus >= 202002L);
#endif
    constexpr probe_alias text = "abc";  // alias-template CTAD (P1814R0)
    static_assert(text.data[0] == 'a');
    return identity(0);
}
]]

-- Header-only library: no sources, just the include directory and install rules.
target("fxstr")
    set_kind("headeronly")
    add_headerfiles("include/*.hpp")
    add_includedirs("include", { public = true })
    add_installfiles("include/*.hpp", { prefixdir = "include" })
    add_installfiles("LICENSE", "COPYRIGHT", { prefixdir = "share/fxstr" })
    on_config(function (target)
        assert(target:check_cxxsnippets(cxx20_probe),
               "fxstr requires C++20 with alias-template CTAD (GCC 13+, Clang 19+, MSVC 19.27+)")
    end)

-- Tests and examples are opt-in, so a bare `xmake` builds only the library target.
target("fxstr_test")
    set_kind("binary")
    set_default(false)
    add_deps("fxstr")
    add_packages("gtest", "fmt")
    add_files("test/*.cpp")
    remove_files("test/contract_abort.cpp")  -- separate CTest helper; see CMakeLists.txt
    add_tests("fxstr")

for _, name in ipairs({ "01_unit_symbols", "02_http_request", "03_runtime_dispatch" }) do
    target("example_" .. name)
        set_kind("binary")
        set_default(false)
        add_deps("fxstr")
        add_packages("fmt")
        add_files("examples/" .. name .. ".cpp")
end
