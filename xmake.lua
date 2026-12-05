-- fxstr: a zero-dependency, header-only fixed-capacity string for C++20.
set_project("fxstr")
set_version("1.2.0")
set_xmakever("2.9.0")

add_rules("mode.debug", "mode.release")

-- Keep compile_commands.json up to date for clangd/clice.
add_rules("plugin.compile_commands.autoupdate")

set_warnings("all", "everything")
set_languages("c++20")

-- The library only requires a C++20 compiler. The probe below fails the configure
-- step with a readable message when concepts, ranges or three-way comparison are
-- missing. <format> is optional and is not part of the check.
local cxx20_probe = [[
#include <compare>
#include <concepts>
#include <ranges>
#include <string_view>

template <std::integral T>
constexpr T identity(T value) { return value; }

int main() {
#if defined(_MSVC_LANG)
    // MSVC reports C++20 through _MSVC_LANG unless /Zc:__cplusplus is enabled.
    static_assert(_MSVC_LANG >= 202002L);
#else
    static_assert(__cplusplus >= 202002L);
#endif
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
               "fxstr requires C++20 or newer (concepts, ranges, three-way comparison)")
    end)

-- Demo, self-test and examples are opt-in so that a bare `xmake` builds nothing else.
target("fxstr_demo")
    set_kind("binary")
    set_default(false)
    add_deps("fxstr")
    add_files("src/*.cpp")

target("fxstr_test")
    set_kind("binary")
    set_default(false)
    add_deps("fxstr")
    add_files("test/*.cpp")
    add_tests("fxstr")

for _, name in ipairs({ "01_compile_time", "02_runtime", "03_interop" }) do
    target("example_" .. name)
        set_kind("binary")
        set_default(false)
        add_deps("fxstr")
        add_files("examples/" .. name .. ".cpp")
end
