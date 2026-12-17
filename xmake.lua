-- fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
set_project("fxstr")
set_version("1.1.0")

add_rules("mode.debug", "mode.release")

-- Keep compile_commands.json up to date for clangd/clice.
add_rules("plugin.compile_commands.autoupdate")

set_warnings("all", "everything")
set_languages("c++20")

-- Development dependencies of the opt-in test and example targets: GoogleTest for the
-- suite and fmt for the examples' output (so they build without <format>). Both come from
-- xmake-repo (or from a local xrepo install directory such as F:\xrepo_install listed in
-- pkg_searchdirs), so no download configuration is needed. They are optional because the
-- header-only library itself is zero-dependency and configures without them.
add_requires("gtest 1.17.0", {optional = true})
add_requires("fmt 12.2.1", {optional = true})

-- The library requires C++20 plus alias-template CTAD (P1814R0), which is what lets
-- `fxstr::fixed_string name = "abc";` deduce the length. The probe below fails the
-- configure step with a readable message when either is missing.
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
    add_tests("fxstr")

for _, name in ipairs({ "01_unit_symbols", "02_http_request", "03_runtime_dispatch" }) do
    target("example_" .. name)
        set_kind("binary")
        set_default(false)
        add_deps("fxstr")
        add_packages("fmt")
        add_files("examples/" .. name .. ".cpp")
end
