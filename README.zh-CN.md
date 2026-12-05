# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#环境要求)

[English](README.md) | **简体中文**

`fxstr` 是一个仅头文件、无依赖的 C++20 定长字符串库。长度是类型的一部分
（`fxstr::fixed_string<8>`），因此实例可以直接作为非类型模板参数，字符串操作也能在常量
表达式中完成。接口实现
[P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
（`std::basic_fixed_string`）。

头文件只使用标准库。对象存放 `N` 个字符和一个结尾 `'\0'`，是标准布局、可平凡复制的
类型，不做堆分配，不要求异常支持，并且仍是结构化类型（可用于非类型模板参数）。

```cpp
#include <fixed_string.hpp>

// 地址是模板参数，检查在编译期完成。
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

constexpr fxstr::fixed_string dns = "10.0.0.1";   // fxstr::fixed_string<8>，长度自动推导
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
```

## 目录

- [环境要求](#环境要求)
- [安装](#安装)
- [用法](#用法)
- [配置](#配置)
- [API](#api)
- [从源码构建](#从源码构建)
- [与 P3094R6 的差异](#与-p3094r6-的差异)
- [项目结构](#项目结构)
- [许可](#许可)

## 环境要求

初始化器中的长度依赖别名模板的类模板实参推导（P1814R0），因此最低版本为：

| 编译器 | 最低版本 | 备注 |
| --- | --- | --- |
| GCC | 12.1 | `<format>` 需要 GCC 13，可选 |
| Clang | 19.1 | `<format>` 需要 libc++ 17 或更新 |
| MSVC | 19.27（VS 2019 16.7） | 使用 `/std:c++20` |
| Apple Clang | 17.0（Xcode 16.3） | `<format>` 取决于 Xcode SDK |

`<format>` 与 `std::from_range` 都是可选的：头文件用特性宏检测，较老的标库上只是少了对应的
功能。异常同样可选，头文件可以用 `-fno-exceptions`（MSVC `/EHs-c-`）编译，此时 `at()`
改为终止进程而不是抛异常。

构建测试与示例需要 [xmake](https://xmake.io) 2.9 或更新版本。编译器过旧时配置阶段会直接
失败并给出提示：

```text
error: fxstr requires C++20 with alias-template CTAD (GCC 12+, Clang 19+, MSVC 19.27+)
```

CI 会在 GCC、Clang（Linux 与 macOS）和 MSVC 上构建并运行自测，覆盖最低编译器版本、
`-fno-exceptions` 构建以及 ASan/UBSan 构建。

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

已安装的前缀目录用法相同：

```bash
xmake install -y fxstr --installdir=/your/prefix
add_includedirs("/your/prefix/include")
```

### CMake

FetchContent：

```cmake
include(FetchContent)

FetchContent_Declare(
    fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG        v1.3.0)

FetchContent_MakeAvailable(fxstr)

target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

已安装的包：

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/your/prefix
cmake --install build
```

```cmake
find_package(fxstr 1.3 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

安装时还会生成 `fxstr.pc`：

```bash
g++ -std=c++20 $(pkg-config --cflags fxstr) main.cpp
```

### vcpkg

仓库自带 overlay port，不需要等待注册表更新：

```bash
git clone https://github.com/0329-at/fxstr.git
vcpkg install fxstr --overlay-ports=./fxstr/ports
```

之后 `find_package(fxstr CONFIG REQUIRED)` 会解析到已安装的包。

### 编译参数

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

    // 2. 拼接结果的长度同样保留在类型里：fixed_string<11>。
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 3. 子串也在编译期完成。
    static_assert(header.substr<9, 2>() == "OK");

    // 4. 运行期互操作：string_view、格式化与哈希容器。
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

字面量构造、比较与拼接遵循 P3094R6 的约定是 `consteval`，只在编译期求值。运行期代码可以
拷贝编译期常量、用迭代器区间构造，或者使用 `fxstr::to_fixed<N>()`：

```cpp
constexpr fxstr::fixed_string method = "GET";    // 常量表达式
fxstr::fixed_string<3> runtime_method = method;  // 拷贝常量
const auto key = fxstr::to_fixed<3>("GET");      // 运行期构造

// fxstr::fixed_string<3> bad = "GET";           // 错误：运行期调用 consteval
// runtime_method == "GET"                       // 错误：运行期调用 consteval 比较
if (runtime_method.view() == "GET") { /* ... */ } // 改用 std::string_view 比较
```

## 配置

默认不需要定义任何宏。可用选项：

| 宏 | 默认值 | 作用 |
| --- | --- | --- |
| `FXSTR_ASSERT(condition)` | `assert(condition)` | 调试构建中前置条件失败时调用的处理函数 |
| `FXSTR_NO_CHECKS` | 未定义 | 去掉契约检查；违反前置条件是未定义行为 |

```cpp
// Release 构建，去掉契约检查。
#define FXSTR_NO_CHECKS
#include <fixed_string.hpp>
```

```cpp
// 复用工程已有的断言处理函数。
#define FXSTR_ASSERT(c) my_assert(c)
#include <fixed_string.hpp>
```

常量求值期间违反前置条件会变成编译错误，运行期则直接终止。版本信息既提供宏，也提供
`std::string_view`：

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 3);
std::cout << fxstr::version;   // "1.3.0"
```

## API

| 类别 | 成员 |
| --- | --- |
| 类型 | `basic_fixed_string<CharT, N>`、`fixed_string<N>`、`fixed_u8string`、`fixed_u16string`、`fixed_u32string`、`fixed_wstring` |
| 构造 | 字符包（`'a', 'b', 'c'`）、字符串字面量（`consteval`）、迭代器区间、范围（`std::from_range`）、拷贝 |
| 工厂 | `to_fixed<N>(string_view)`、`to_fixed<N>("literal")` |
| 容量 | `size()`、`length()`、`max_size()`、`empty()`；也可当值使用，如 `decltype(s)::size` |
| 元素访问 | `operator[]`、`at()`、`front()`、`back()` |
| 迭代 | `begin()`、`end()`、`cbegin()`、`cend()`、`rbegin()`、`rend()`、`crbegin()`、`crend()` |
| 转换 | `c_str()`、`data()`、`view()`、隐式 `operator std::string_view()` |
| 子串 | `substr<Pos, Count = N - Pos>()` |
| 查找 | `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare`、`npos` |
| 拼接 | `fixed + fixed`、`fixed + char`、`char + fixed`、`fixed + literal`、`literal + fixed` |
| 比较 | `==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>`，支持 `fixed_string` 之间以及与字面量比较 |
| 流输出 | `operator<<` |
| 哈希 | `std::hash<basic_fixed_string<...>>`（与 `string_view` 互通）、`fxstr::hash`（编译期 FNV-1a） |
| 格式化 | 有 `<format>` 时的 `std::formatter<basic_fixed_string<...>>` |

`to_fixed`、查找函数与 `fxstr::hash` 是对 P3094R6 的扩展，其余接口遵循提案。

### 编译期属性

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // size 是编译期常量
static_assert(s.size == 3);            // 也可以当值使用
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 个字符加结尾 '\0'
```

### 查找与哈希

```cpp
constexpr fxstr::fixed_string path = "/index.html";

static_assert(path.starts_with('/'));
static_assert(path.ends_with(".html"));
static_assert(path.contains("index"));
static_assert(path.find('.') == 6);
static_assert(path.rfind('.') == 6);
static_assert(path.find("data") == fxstr::fixed_string<11>::npos);

// std::hash 与 string_view 互通；fxstr::hash 可用于常量表达式。
static_assert(fxstr::hash{}(path) == fxstr::hash{}("/index.html"));
```

### 作为非类型模板参数

```cpp
template <fxstr::fixed_string Command>
constexpr int parse() {
    if constexpr (Command == "start") return 1;
    else if constexpr (Command == "stop") return 2;
    else return 0;
}

static_assert(parse<"start">() == 1);
```

## 从源码构建

```bash
# 显式指定工具链（gcc、clang、msvc 或 mingw）。
xmake f -c -y --toolchain=gcc

# 自测与示例是可选目标。
xmake build -y fxstr_test example_01_compile_time example_02_runtime example_03_interop
xmake run fxstr_test
xmake run example_01_compile_time

# 或者通过 xmake 的测试运行器执行。
xmake test -y
```

CMake 构建提供同样的示例：

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
```

## 与 P3094R6 的差异

| 主题 | fxstr | P3094R6 |
| --- | --- | --- |
| 字面量构造、比较、拼接 | `consteval` | `consteval` |
| 子串 | 提供 `substr<Pos, Count>()` | 未提供 |
| 查找 | 提供 `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare`、`npos` | 未提供 |
| 编译期哈希 | 提供 `fxstr::hash` | 未提供 |
| 运行期工厂 | 提供 `to_fixed<N>()` | 未提供 |
| `<format>` 支持 | 由特性宏守护 | 始终可用 |

## 项目结构

```text
.
├── include/fixed_string.hpp    # 库本体（单头文件）
├── test/main.cpp               # 自测：编译期与运行期检查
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

## 许可

MIT，见 [LICENSE](LICENSE)。Copyright (c) 2026 0329-at。
