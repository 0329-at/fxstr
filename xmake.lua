-- fxstr: a single-header, standard-library-only fixed-capacity string for C++20.
set_project("fxstr")
set_version("1.0.0")

add_rules("mode.debug", "mode.release")

-- Keep compile_commands.json up to date for clangd/clice.
add_rules("plugin.compile_commands.autoupdate")

set_warnings("all", "everything")
set_languages("c++20")

-- GoogleTest for the test suite. The package definition below is local because it
-- prefers mirrors that are reachable from networks where github.com is slow; the
-- official URL stays as the last fallback (for CI runners and other fast networks).
package("gtest")
    set_homepage("https://github.com/google/googletest")
    set_description("Google Testing and Mocking Framework.")
    set_license("BSD-3-Clause")

    local archive = "https://github.com/google/googletest/archive/refs/tags/v$(version).zip"
    add_urls("https://ghfast.top/" .. archive, { alias = "ghfast" })
    add_urls("https://gh-proxy.com/" .. archive, { alias = "gh-proxy" })
    add_urls(archive, { alias = "github" })
    add_versions("1.17.0", "40d4ec942217dcc84a9ebe2a68584ada7d4a33a8ee958755763278ea1c5e18ff")

    add_configs("main", { description = "Link the gtest_main entry point.",
                          default = false, type = "boolean" })

    on_load(function (package)
        package:add("links", "gtest")
        if package:config("main") then
            package:add("links", "gtest_main")
        end
    end)

    on_install(function (package)
        local configs = {
            "-DBUILD_GMOCK=OFF",
            "-DINSTALL_GTEST=ON",
            "-DCMAKE_BUILD_TYPE=" .. (package:is_debug() and "Debug" or "Release"),
            "-DBUILD_SHARED_LIBS=" .. (package:config("shared") and "ON" or "OFF"),
        }
        import("package.tools.cmake").install(package, configs)
    end)
package_end()

add_requires("gtest 1.17.0", {configs = {main = false}})

-- The library requires C++20 plus alias-template CTAD (P1814R0), which is what lets
-- `fxstr::fixed_string name = "abc";` deduce the length. The probe below fails the
-- configure step with a readable message when either is missing.
local cxx20_probe = [[
#include <compare>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string_view>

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
    add_packages("gtest")
    add_files("test/*.cpp")
    add_tests("fxstr")

for _, name in ipairs({ "01_unit_symbols", "02_http_request", "03_runtime_dispatch" }) do
    target("example_" .. name)
        set_kind("binary")
        set_default(false)
        add_deps("fxstr")
        add_files("examples/" .. name .. ".cpp")
end
