# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#环境要求)

[English](README.md) | **简体中文**

`fxstr` 是面向 C++20 的固定容量字符串库，只包含头文件，不依赖第三方库。字符串长度是
类型的一部分（`fxstr::fixed_string<8>`），因此可以直接作为非类型模板参数使用，构造、
拼接、比较与取子串均可在常量表达式中完成。接口实现
[P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
（`std::basic_fixed_string`），并额外提供 `substr<Pos, Count>()`。

```cpp
#include <fixed_string.hpp>

// 地址是模板参数，整个检查在编译期完成。
template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4() {
    unsigned dots = 0, digits = 0, octet = 0;
    for (char c : Address) {
        if (c == '.') {
            if (digits == 0 || octet > 255) return false;
            octet = 0, digits = 0, ++dots;
        } else if (c >= '0' && c <= '9') {
            if (++digits > 3) return false;
            octet = octet * 10 + static_cast<unsigned>(c - '0');
        } else {
            return false;
        }
    }
    return dots == 3 && digits > 0 && octet <= 255;
}

constexpr fxstr::fixed_string dns = "10.0.0.1";   // 推导为 fxstr::fixed_string<8>
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
```

## 目录

- [特性](#特性)
- [环境要求](#环境要求)
- [安装](#安装)
- [用法](#用法)
- [配置](#配置)
- [编译期语义](#编译期语义)
- [API](#api)
- [从源码构建](#从源码构建)
- [已验证配置](#已验证配置)
- [与 P3094R6 的差异](#与-p3094r6-的差异)
- [项目结构](#项目结构)
- [许可证](#许可证)

## 特性

| 项目 | 说明 |
| --- | --- |
| 形式 | 单头文件，`#include <fixed_string.hpp>` |
| 依赖 | 仅 C++ 标准库 |
| 对象布局 | `N + 1` 字节，末尾为 `'\0'`；标准布局、可平凡复制 |
| 堆分配 | 无 |
| 异常 | 非必需，支持 `-fno-exceptions` |
| 接口 | P3094R6 `std::basic_fixed_string` |


## 环境要求

库本身只有一个头文件，需要支持 C++20 的编译器（concepts、ranges 与三路比较）。最低版本：

| 编译器 | 最低版本 | 说明 |
| --- | --- | --- |
| GCC | 11.1 | `<format>` 需要 GCC 13，可选 |
| Clang | 14.0 | `<format>` 需要 libc++ 17 或更高 |
| MSVC | 19.30（VS 2022 17.0） | 使用 `/std:c++20` 编译 |
| Apple Clang | 15.0 | `<format>` 取决于 Xcode SDK |

`<format>` 与 `std::from_range` 都是可选项。头文件通过特性测试宏探测它们，旧标准库上
只会缺少对应的扩展能力。异常同样可选：头文件可用 `-fno-exceptions`（MSVC
`/EHs-c-`）编译，此时 `at()` 越界会终止程序而不是抛出异常。

从初始化表达式推导长度（`fxstr::fixed_string s = "abc";`）依赖别名模板的类模板实参
推导，GCC 11 与 Clang 14 尚未实现。头文件在这些编译器上仍可编译，只需显式写出长度：
`fxstr::fixed_string<3> s = "abc";`。

构建测试与示例还需要 [xmake](https://xmake.io) 2.9 或更高版本。编译器不支持 C++20 时，
配置阶段会给出明确报错：

```text
error: fxstr requires C++20 or newer (concepts, ranges, three-way comparison)
```

## 安装

### 单头文件

```bash
git clone https://github.com/0329-at/fxstr.git
cp fxstr/include/fixed_string.hpp your_project/include/
```

### xmake

```lua
add_includedirs("path/to/fxstr/include")
```

也可以先安装到指定前缀：

```bash
xmake install -y fxstr --installdir=/your/prefix
add_includedirs("/your/prefix/include")
```

### CMake

通过 FetchContent 引入：

```cmake
include(FetchContent)

FetchContent_Declare(
    fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG        v1.2.0)

FetchContent_MakeAvailable(fxstr)

target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

使用已安装的包：

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/your/prefix
cmake --install build
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

安装同时会生成 `fxstr.pc`：

```bash
g++ -std=c++20 $(pkg-config --cflags fxstr) main.cpp
```

### vcpkg

仓库自带 overlay port，无需等待 vcpkg 仓库更新：

```bash
git clone https://github.com/0329-at/fxstr.git
vcpkg install fxstr --overlay-ports=./fxstr/ports
```

安装后按常规方式使用 `find_package(fxstr CONFIG REQUIRED)`。

### 直接使用编译器参数

```bash
g++ -std=c++20 -Ipath/to/fxstr/include main.cpp
```

## 用法

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. 长度由字面量推导：fixed_string<4>。
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. 拼接结果的长度仍在类型中：fixed_string<11>。
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 3. 子串同样在编译期计算。
    static_assert(header.substr<9, 2>() == "OK");

    // 4. 运行时互操作：string_view、格式化与哈希容器。
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<11>, int> counters;
    ++counters[header];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(header));
}
```

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## 配置

所有宏都是可选的：

| 宏 | 默认值 | 作用 |
| --- | --- | --- |
| `FXSTR_ASSERT(condition)` | `assert(condition)` | 调试构建中前置条件失败时调用的处理函数 |
| `FXSTR_NO_CHECKS` | 未定义 | 移除契约检查；违反前置条件属于未定义行为 |

```cpp
// 发布构建中关闭契约检查。
#define FXSTR_NO_CHECKS
#include <fixed_string.hpp>
```

```cpp
// 将调试断言接入已有的处理函数。
#define FXSTR_ASSERT(c) my_assert(c)
#include <fixed_string.hpp>
```

前置条件违规在常量求值期间是编译错误，在运行期则直接终止程序。版本信息同时提供宏与
`std::string_view` 两种形式：

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 2);
std::cout << fxstr::version;   // "1.2.0"
```

## 编译期语义

按照 P3094R6，字面量构造、比较与拼接都是 `consteval`，必须出现在常量表达式中。运行时
代码通过拷贝编译期常量或从迭代器区间构造来得到字符串：

```cpp
constexpr fxstr::fixed_string method = "GET";    // 常量表达式
fxstr::fixed_string<3> runtime_method = method;  // 拷贝编译期常量

// fxstr::fixed_string<3> bad = "GET";           // 错误：运行期调用 consteval
// runtime_method == "GET"                       // 错误：运行期调用 consteval 比较
if (runtime_method.view() == "GET") { /* ... */ } // 以 std::string_view 比较
```

## API

| 类别 | 成员 |
| --- | --- |
| 类型 | `basic_fixed_string<CharT, N>`、`fixed_string<N>`、`fixed_u8string`、`fixed_u16string`、`fixed_u32string`、`fixed_wstring` |
| 构造 | 字符包（`'a', 'b', 'c'`）、字符串字面量（`consteval`）、迭代器区间、range（`std::from_range`）、拷贝 |
| 容量 | `size()`、`length()`、`max_size()`、`empty()`；也可作为值使用，如 `decltype(s)::size` |
| 元素访问 | `operator[]`、`at()`、`front()`、`back()` |
| 迭代 | `begin()`、`end()`、`cbegin()`、`cend()`、`rbegin()`、`rend()`、`crbegin()`、`crend()` |
| 转换 | `c_str()`、`data()`、`view()`、隐式 `operator std::string_view()` |
| 子串 | `substr<Pos, Count = N - Pos>()`（扩展） |
| 拼接 | `fixed + fixed`、`fixed + char`、`char + fixed`、`fixed + 字面量`、`字面量 + fixed` |
| 比较 | `==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>`，支持 `fixed_string` 与字符串字面量 |
| 流输出 | `operator<<` |
| 哈希 | `std::hash<basic_fixed_string<...>>` |
| 格式化 | `<format>` 可用时的 `std::formatter<basic_fixed_string<...>>` |

### 编译期属性

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // 长度是编译期常量
static_assert(s.size == 3);            // 也可作为值使用
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 个字符加结尾 '\0'
```

### 非类型模板参数

```cpp
template <fxstr::fixed_string Command>
constexpr int parse() {
    if constexpr (Command == "start") return 1;
    else if constexpr (Command == "stop") return 2;
    else return 0;
}

static_assert(parse<"start">() == 1);
```

### 运行时构造

```cpp
std::optional<fxstr::fixed_string<4>> to_fixed(std::string_view text) {
    if (text.size() != 4) return std::nullopt;
    return fxstr::fixed_string<4>(text.begin(), text.end());
}
```

## 从源码构建

```bash
# 指定工具链（gcc、clang、msvc 或 mingw）。
xmake f -c -y --toolchain=gcc

# 自测与示例是需要显式指定的目标。
xmake build -y fxstr_test example_01_compile_time example_02_runtime example_03_interop
xmake run fxstr_test
xmake run example_01_compile_time

# 也可以通过 xmake 的测试运行器执行。
xmake test -y
```

CMake 构建提供相同的示例：

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
```

`xmake project -k compile_commands` 会重新生成 `compile_commands.json`（每次构建也会
自动刷新），为 clangd、clice 提供完整的编译参数。

## 已验证配置

| CI 任务 | 环境 | 覆盖范围 |
| --- | --- | --- |
| ubuntu gcc / clang | 最新 GCC 与 Clang | 构建、自测、示例 |
| windows msvc | Visual Studio 2022 | 构建、自测、示例 |
| macos clang | 最新 Apple Clang | 构建、自测、示例 |
| minimum gcc / clang | GCC 11.1、Clang 14（Ubuntu 22.04） | 以 `-Werror` 编译头文件 |
| no exceptions | GCC，`-fno-exceptions`，含/不含 `FXSTR_NO_CHECKS` | 自测 |
| sanitizers | GCC，ASan 与 UBSan | 自测 |
| cmake | CMake 安装、`find_package`、pkg-config | 消费方工程 |

最低版本任务只编译头文件，因为自测与示例依赖 `std::format`。

## 与 P3094R6 的差异

| 项目 | fxstr | P3094R6 |
| --- | --- | --- |
| 字面量构造、比较、拼接 | `consteval` | `consteval` |
| 子串 | 提供 `substr<Pos, Count>()` | 未提供 |
| `<format>` 支持 | 通过特性宏守护 | 始终可用 |

`substr` 是唯一的功能扩展，其余接口遵循提案。

## 项目结构

```text
.
├── include/fixed_string.hpp    # 库（单头文件）
├── test/main.cpp               # 自测：编译期断言与运行期检查
├── examples/                   # 示例程序
├── ci/                         # CI 使用的头文件检查与消费方工程
├── cmake/                      # CMake 包配置与 pkg-config 模板
├── ports/fxstr/                # vcpkg overlay port
├── CMakeLists.txt              # 供 FetchContent 使用的 CMake INTERFACE 目标
├── xmake.lua                   # 构建系统：库、测试、示例
├── CHANGELOG.md
├── LICENSE
└── COPYRIGHT
```

## 许可证

MIT，详见 [LICENSE](LICENSE)。Copyright (c) 2026 0329-at。
