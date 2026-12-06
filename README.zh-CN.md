# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[English](README.md) | **简体中文**

一个只需要一个头文件、只依赖标准库的 C++20 定长字符串。长度是类型的一部分，因此字符串
可以作为非类型模板参数，在编译期完成校验。

```cpp
#include <fixed_string.hpp>

template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4()
{
    std::size_t parts = 0;
    std::size_t digits = 0;
    unsigned value = 0;

    for (char c : Address.view()) {
        if (c == '.') {
            if (digits == 0 || value > 255) return false;
            ++parts;
            digits = 0;
            value = 0;
        } else if (c >= '0' && c <= '9') {
            if (digits == 3) return false;                  // 超过三位数字
            if (digits != 0 && value == 0) return false;    // 前导零
            value = value * 10 + static_cast<unsigned>(c - '0');
            ++digits;
        } else {
            return false;
        }
    }
    return parts == 3 && digits != 0 && value <= 255;
}

constexpr auto dns = "10.0.0.1";
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
static_assert(!is_valid_ipv4<"192.168.01.1">());
```

## 目录

- [环境要求](#环境要求)
- [安装](#安装)
- [用法](#用法)
- [API](#api)
- [配置](#配置)
- [编译期语义](#编译期语义)
- [从源码构建](#从源码构建)
- [测试](#测试)
- [与 P3094R6 的差异](#与-p3094r6-的差异)
- [项目结构](#项目结构)
- [许可证](#许可证)

## 环境要求

长度由初始化表达式推导（`fxstr::fixed_string s = "abc";`），依赖别名模板的类模板实参
推导（P1814R0）。首个实现该特性的版本即最低要求：

| 编译器      | 最低版本 |
| ----------- | -------- |
| GCC         | 13.1 |
| Clang       | 19.1 |
| MSVC        | 19.27（VS 2019 16.7） |
| Apple Clang | 17.0（Xcode 16.3） |

`std::format` 支持是可选的：标准库提供 `<format>` 时启用（GCC 13、libc++ 17、MSVC
19.30），否则不声明格式化特化。

MSVC 19.27 能从字符串字面量推导长度，但无法从字符包推导
（`fixed_string{'a', 'b'}`），这种写法请显式给出长度；其余场景与快速开始中的写法一致。

配置阶段会运行一段探测代码，编译器低于上表时直接报错并给出提示。

## 安装

### 直接复制头文件

```cpp
// 把 path/to/fxstr/include 加入包含路径，然后：
#include <fixed_string.hpp>
```

### xmake

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

### CMake

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.0.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

已安装的包：

```cmake
find_package(fxstr 1.0 CONFIG REQUIRED)
target_link_libraries(app PRIVATE fxstr::fxstr)
```

### vcpkg（overlay port）

```bash
vcpkg install fxstr --overlay-ports=ports
```

### pkg-config

```bash
c++ -std=c++20 app.cpp $(pkg-config --cflags fxstr)
```

## 用法

类型不可变：长度固定，字节内容是字符加一个结尾的 `'\0'`，每次拷贝互相独立。

```cpp
constexpr fxstr::fixed_string method = "GET";
constexpr fxstr::fixed_string path = "/users/42";
constexpr auto request_line = method + ' ' + path;
static_assert(request_line == "GET /users/42");
```

任何 `fixed_string` 都可以作为非类型模板参数：

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
```

运行时才确定的字符串使用迭代器对或字符包构造，因为字面量构造函数是 `consteval`：

```cpp
std::string_view input = "runtime";
fxstr::fixed_string<7> text(input.begin(), input.end());
```

查找与切片与 `std::string_view` 一致：

```cpp
constexpr fxstr::fixed_string url = "https://example.com/index.html";

static_assert(url.starts_with("https://"));
static_assert(url.ends_with(".html"));
static_assert(url.find("example") == 8);
static_assert(url.substr<8, 7>() == "example");
```

格式化复用 `std::string_view` 的格式化器，宽度和对齐可直接使用：

```cpp
std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
```

## API

| 分组   | 成员 |
| ------ | ---- |
| 类型   | `basic_fixed_string<CharT, N>`、`fixed_string<N>`、`fixed_u8string<N>`、`fixed_u16string<N>`、`fixed_u32string<N>`、`fixed_wstring<N>` |
| 构造   | 字符包、`consteval` 字面量、迭代器对、`std::from_range`、拷贝 |
| 容量   | `size`、`length`、`max_size`（整型常量）、`empty` |
| 元素   | `operator[]`、`at`、`front`、`back`、`data`、`c_str` |
| 迭代器 | `begin`、`end`、`cbegin`、`cend`、`rbegin`、`rend`、`crbegin`、`crend` |
| 操作   | `substr<Pos, Count>`、`swap` |
| 查找   | `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare`、`npos` |
| 转换   | `view`、隐式转换为 `std::basic_string_view` |
| 比较   | 字符串之间的 `==`、`<=>`；与字面量的 `consteval` `==`、`<=>` |
| 哈希   | `std::hash` 特化 |
| 格式化 | `std::formatter` 特化、`operator<<` |

`substr` 和查找函数是扩展，其余接口遵循 P3094R6。

## 配置

| 宏 | 默认值 | 作用 |
| -- | ------ | ---- |
| `FXSTR_ASSERT` | `assert` | 运行时前置条件失败时调用。 |
| `FXSTR_NO_CHECKS` | 未定义 | 完全去掉检查，前置条件失败变成未定义行为。 |

不要求异常支持：启用异常时 `at` 抛出 `std::out_of_range`，否则调用 `std::abort()`。
常量求值期间违反前置条件是编译错误，运行期则终止进程。

版本号既可用于预处理器，也可作为常量使用：

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1);
static_assert(FXSTR_VERSION_MINOR == 0);
static_assert(fxstr::version == "1.0.0");
```

## 编译期语义

与 P3094R6 一致，字面量构造函数和接收字面量的运算符都是 `consteval`，因此不能在运行期
用字面量构造 `fixed_string`：

```cpp
fxstr::fixed_string<3> a{"abc"};              // 错误：运行期调用 consteval
fxstr::fixed_string<3> b("abc");              // 错误：没有匹配的构造函数
fxstr::fixed_string<3> c(std::string_view{"abc"}.begin(), ...);  // 可以：迭代器对
```

与字面量的比较、拼接同理；运行期请通过 `view()` 或与另一个 `constexpr` 字符串比较。

## 从源码构建

```bash
xmake f -y                        # Windows 无 MSVC 时用 xmake f -p mingw -y
xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake run example_02_http_request
xmake test
```

示例也可以用 CMake 构建：

```bash
cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON
cmake --build build
./build/example_01_unit_symbols
```

## 测试

测试使用 GoogleTest，由 xmake 自动安装：

```bash
xmake test
xmake run fxstr_test --gtest_filter='Search.*'
```

| 文件 | 覆盖内容 |
| ---- | -------- |
| `test/construction_test.cpp` | 构造函数、推导指引、版本宏 |
| `test/access_test.cpp` | 容量、元素访问、迭代器、子串 |
| `test/search_test.cpp` | `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare` |
| `test/interop_test.cpp` | 拼接、比较、`swap`、哈希、格式化 |

## 与 P3094R6 的差异

| 特性 | fxstr | P3094R6 |
| ---- | ----- | ------- |
| `substr<Pos, Count>` | 提供 | 不提供 |
| 查找函数 | 提供 | 不提供 |

字面量构造、比较和拼接在两者中都是 `consteval`，并且两者都要求别名模板 CTAD。

## 项目结构

```
include/fixed_string.hpp   库本身
test/                      GoogleTest 测试套件
examples/                  单位符号、HTTP 请求行、运行期分发
ci/                        编译检查与 CMake 消费者
cmake/                     包配置与 pkg-config 模板
ports/fxstr/               vcpkg overlay port
```

## 许可证

MIT，见 [LICENSE](LICENSE)。
