set_project("fixed_string")
set_version("1.0.0")
set_xmakever("2.9.0")

add_rules("mode.debug", "mode.release")

-- Windows 上 xmake 默认使用 MSVC；没有安装 Visual Studio 时自动回退到 MinGW。
-- 手动执行 `xmake f --toolchain=xxx` 时不干预。
local use_mingw = get_config("toolchain") == "mingw"
if is_plat("windows") and not get_config("toolchain") then
    if not (os.getenv("VSCMD_VER") or os.getenv("VSINSTALLDIR") or os.getenv("VCINSTALLDIR")) then
        set_toolchains("mingw")
        use_mingw = true
    end
end

-- 生成 compile_commands.json（clice / clangd 等 LSP 使用），构建时自动更新。
add_rules("plugin.compile_commands.autoupdate")

set_warnings("all", "everything")

-- 库本身只要求 C++20；下面 demo / test 使用 C++23（std::println、std::from_range）。
set_languages("c++20")

-- 仅头文件库：没有源文件，只暴露 include/ 与安装规则。
target("fixed_string")
    set_kind("headeronly")
    add_headerfiles("include/*.hpp")
    add_includedirs("include", { public = true })
    add_installfiles("include/*.hpp", { prefixdir = "include" })

-- 示例程序：用编译期 fixed_string 解析 IPv4 地址。
target("fixed_string_demo")
    set_kind("binary")
    set_languages("c++23")
    set_default(false)
    add_deps("fixed_string")
    add_files("src/*.cpp")
    -- MinGW 的 std::print/std::println 实现在 libstdc++exp 里
    if use_mingw then
        add_ldflags("-lstdc++exp", { force = true })
    end

-- 库自检：`xmake test` 或 `xmake run fixed_string_test`
target("fixed_string_test")
    set_kind("binary")
    set_languages("c++23")
    set_default(false)
    add_deps("fixed_string")
    add_files("test/*.cpp")
    add_tests("fixed_string")
    if use_mingw then
        add_ldflags("-lstdc++exp", { force = true })
    end

-- 对外使用示例：examples/ 下每个文件一个可执行目标（默认不构建）。
for _, name in ipairs({ "01_compile_time", "02_runtime", "03_interop" }) do
    target("example_" .. name)
        set_kind("binary")
        set_languages("c++23")
        set_default(false)
        add_deps("fixed_string")
        add_files("examples/" .. name .. ".cpp")
        if use_mingw then
            add_ldflags("-lstdc++exp", { force = true })
        end
end
