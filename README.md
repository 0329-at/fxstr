# fixed_string

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![header-only](https://img.shields.io/badge/header--only-yes-brightgreen.svg)](#快速开始)
[![license](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![version](https://img.shields.io/badge/version-1.0.0-informational.svg)](COPYRIGHT)

一个**零依赖、只头文件**的 C++ 编译期定长字符串，接口参考
[P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)，命名空间为 `fxstr`。
字符串长度是类型的一部分，因此可以直接作为非类型模板参数（NTTP），所有字符都存放在对象内部，
**没有堆分配**。

Copyright (c) 2026 0329-at，以 [MIT 许可证](LICENSE) 发布，详见 [版权与许可](#版权与许可)。

```cpp
#include <fixed_string.hpp>
#include <print>

template <fxstr::fixed_string Name, int Id>
struct event {
    static constexpr auto name = Name;
    static constexpr int id = Id;
};

using boot = event<"boot", 1>;
static_assert(boot::name == "boot");

int main() {
    constexpr fxstr::fixed_string greeting = "hello";        // 长度由字面量推导
    constexpr auto message = greeting + ", fixed_string!";   // 编译期拼接
    std::println("{} ({} 个字符)", message, message.size()); // message 是 fixed_string<20>
}
```

## 版本与平台支持

| 项目 | 说明 |
| --- | --- |
| 库头文件 | **C++20** 起可用；C++23 自动启用 `std::from_range` 构造；C++26 自动启用 `= delete("原因")`、`[[nodiscard("原因")]]` |
| 示例与自检 | 统一使用 **C++23**（`std::print` / `std::println`、`std::from_range`） |
| GCC | 实测 **16.2.0**：库头文件在 C++20 / C++23 / C++26 下编译通过（C++20 为头文件级验证），演示、自检与示例在 C++23 下编译并运行通过 |
| Clang | 实测 **23.1.5**（`--target=x86_64-w64-windows-gnu`）：库头文件在 C++20 / C++23 / C++26 下完成语法与常量求值检查，C++23 示例同样通过（本机没有 MSVC 链接器，未做链接） |
| MSVC | **19.36+**：CI 覆盖（`msvc` 矩阵），依赖 C++20 的 `<format>`、concepts、ranges |
| Apple Clang | Xcode 16 / macOS 15 及以上理论兼容（CI 覆盖 `macos-latest` + clang） |
| 构建系统 | xmake **>= 2.9.0**；Windows 上没有 MSVC 时 `xmake.lua` 自动回退 MinGW |
| 操作系统 | Windows / Linux / macOS（MSVC、MinGW、GCC、Clang 均可） |

版本记录：

- **v1.0.0**（2026 年 12 月）：首个发布版本，库接口稳定，含自检与 3 个对外使用示例。

## 特性

- **纯头文件**：只有一个 `include/fixed_string.hpp`，不依赖任何第三方库；
- **长度在类型里**：`basic_fixed_string<CharT, N>`，可直接作为 NTTP 使用；
- **零堆分配**：字符存放在对象内部的 `CharT[N + 1]` 数组中（含结尾 `'\0'`），
  `std::is_trivially_copyable` 为真，可以按位复制；
- **完整的字符串接口**：迭代器、`operator[]`/`at`/`front`/`back`、`size`/`length`/`max_size`/`empty`、
  `c_str`/`data`/`view`、隐式 `std::basic_string_view` 转换；
- **编译期拼接**：`fixed_string + fixed_string`、`+ char`、`+ 字面量` 以及反过来的写法；
- **比较**：`==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>`，支持与其它长度的 fixed_string 及字符串字面量比较；
- **与标准库集成**：`std::hash`、`std::formatter`、`std::from_range` 构造（C++23）、`operator<<`；
- **额外扩展**：`substr<Pos, Count = N - Pos>()` 编译期取子串；
- **多标准兼容**：同一份头文件在 C++20/23/26 下都能编译，新特性用特性测试宏自动开启。

## 快速开始

```cpp
#include <fixed_string.hpp>

constexpr fxstr::fixed_string name = "fixed_string";  // 长度自动推导：fixed_string<12>
constexpr auto title = name + " v1.0";                // 结果是 fixed_string<16>
static_assert(title == "fixed_string v1.0");
static_assert(title.substr<13, 4>() == "v1.0");
```

把 `include/` 加进 include 路径即可，不需要链接任何库（Windows 上 MinGW 的 `std::print` 实现位于
`libstdc++exp`，示例目标会帮你自动加 `-lstdc++exp`）。

## 集成方式

### 方式一：直接拷贝头文件

把 [`include/fixed_string.hpp`](include/fixed_string.hpp) 拷到工程里：

```cmake
# CMakeLists.txt
target_include_directories(app PRIVATE path/to/fixed_string/include)
```

```lua
-- xmake.lua
add_includedirs("path/to/fixed_string/include")
```

### 方式二：作为 xmake 子工程（推荐）

本仓库的 `xmake.lua` 导出 `fixed_string` 这个 headeronly target：

```lua
add_deps("fixed_string")            -- 复制/子模块到本地后直接依赖
-- 或者：add_deps("fixed_string", {public = true})
```

### 方式三：仓库内直接使用

克隆本仓库，在任意工程里 `add_includedirs("third_party/fixed_string/include")`。

> 尚未发布到 xrepo；`add_requires("fixed_string")` 暂时无效，请使用上面三种方式。

## 构建与测试

```bash
xmake                                   # 配置（Windows 无 MSVC 时自动回退 MinGW）
xmake build -y fixed_string_demo fixed_string_test \
    example_01_compile_time example_02_runtime example_03_interop
xmake run example_01_compile_time       # 编译期用法
xmake run example_02_runtime            # 运行期用法
xmake run example_03_interop            # 与标准库互操作
xmake test -y                           # 运行库自检（test/main.cpp）
```

`test/main.cpp` 同时覆盖编译期断言与运行期行为（`swap`、`at` 越界抛异常、`unordered_map`、
`std::hash`、`std::format` 对齐、隐式 `string_view` 转换等）。

## 对外使用示例

| 文件 | 演示内容 |
| --- | --- |
| [`examples/01_compile_time.cpp`](examples/01_compile_time.cpp) | NTTP 用法、字面量推导长度、编译期拼接、`substr`、`static_assert` |
| [`examples/02_runtime.cpp`](examples/02_runtime.cpp) | 运行期 `string_view` → `fixed_string` 转换、`std::format` 对齐、`unordered_map` 键 |
| [`examples/03_interop.cpp`](examples/03_interop.cpp) | `std::string` / `std::string_view` 互转、`<ranges>` 算法、反向迭代器 |

## API 概览

```cpp
template <typename CharT, std::size_t N>
class basic_fixed_string;

template <std::size_t N> using fixed_string    = basic_fixed_string<char, N>;
template <std::size_t N> using fixed_u8string  = basic_fixed_string<char8_t, N>;
template <std::size_t N> using fixed_u16string = basic_fixed_string<char16_t, N>;
template <std::size_t N> using fixed_u32string = basic_fixed_string<char32_t, N>;
template <std::size_t N> using fixed_wstring   = basic_fixed_string<wchar_t, N>;
```

| 类别 | 接口 |
| --- | --- |
| 构造 | 字面量、逐字符（`fixed_string{'a','b','c'}`）、迭代器区间、`std::from_range`（C++23） |
| 容量 | `size` / `length` / `max_size`（`integral_constant`，`s.size` 和 `s.size()` 都可用）、`empty` |
| 访问 | `operator[]`、`at`（越界抛 `std::out_of_range`）、`front`、`back`、`data`、`c_str`、`view` |
| 迭代 | `begin`/`end`/`cbegin`/`cend`/`rbegin`/`rend`/`crbegin`/`crend` |
| 拼接 | `fixed + fixed`、`fixed + char`、`char + fixed`、`fixed + 字面量`、`字面量 + fixed` |
| 比较 | `==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>`（与 fixed_string 或字面量） |
| 子串 | `substr<Pos, Count = N - Pos>()`（扩展） |
| 其他 | `swap`、`std::hash`、`std::formatter`、`std::string_view` 隐式转换、`operator<<` |

## 与 P3094R6 的差异

- **字面量相关的运算符是 `constexpr`，不是 `consteval`**：运行期变量也能和字面量比较/拼接
  （`consteval` 的写法在运行期会直接编译失败，这是有意放宽）；
- 额外提供 `substr<Pos, Count>()`；
- `from_range` 构造、`std::formatter`、`std::hash` 等用特性宏守护，C++20 下缺少对应设施时不会报错；
- C++26 下删除堆分配版本 `operator new`，用 `= delete("...")` 给出可读的编译错误；
- 头文件同时提供 `std::hash` 与 `std::formatter` 特化，省去用户侧样板代码。

## 目录结构

```
include/fixed_string.hpp      # 库本体（唯一必需文件）
src/main.cpp                  # 演示：编译期解析 IPv4 地址
test/main.cpp                 # 自检（xmake test）
examples/                     # 对外使用示例：01 编译期 / 02 运行期 / 03 标准库互操作
xmake.lua                     # 构建脚本（库 + 演示 + 自检 + 示例）
.clang-format                 # 代码风格
.github/workflows/ci.yml      # GitHub Actions（四平台编译器矩阵）
LICENSE                       # MIT 全文
COPYRIGHT                     # 版权声明（SPDX 约定）
```

## 版权与许可

- **许可证**：MIT，完整条款见 [`LICENSE`](LICENSE)。
- **版权**：Copyright (c) 2026 0329-at。
- **COPYRIGHT 文件**：本仓库根目录提供 [`COPYRIGHT`](COPYRIGHT) 作为独立的版权声明文件。
- **SPDX 约定**：每个源文件头部都带 `SPDX-License-Identifier: MIT` 与 `Copyright (c) 2026 0329-at`，
  机器可读、便于合规扫描。
- **第三方代码**：库接口按 P3094R6 提案的公开接口实现，未复制任何第三方库代码；`std::hash` 与
  `std::formatter` 特化直接复用标准库，不引入额外依赖。

如需在文档或二进制发布物中标注版权，请使用：

```
Copyright (c) 2026 0329-at
SPDX-License-Identifier: MIT
```
