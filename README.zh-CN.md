<!-- SPDX-License-Identifier: LicenseRef-MITNC-1.1 -->
<!-- Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE -->
<!-- Copyright (c) 2026 0329-at -->
# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MITNC-1.1](https://img.shields.io/badge/License-MITNC--1.1-red.svg)](LICENSE)

[English](README.md) | **简体中文**

`fxstr` 是一个仅头文件的 C++20 固定长度字符串库。长度是类型的一部分，因此字符串可以直接作为非类型模板参数，在编译期完成校验、拼接和查找；同一个类型也可以在运行期正常使用。库只依赖标准库，不需要单独编译。

## 特点

- **长度进类型**：`fxstr::fixed_string<6>` 表示长度固定为 6 的字符串，内容可以在编译期检查。
- **编译期和运行期都能用**：字面量可以在编译期处理，运行期也可以从迭代器或字符序列构造。
- **常用操作齐全**：比较、拼接、截取、查找、哈希、格式化和流输出。
- **支持五种字符类型**：`char`、`wchar_t`、`char8_t`、`char16_t`、`char32_t`。
- **引入简单**：支持直接包含头文件，也支持 CMake 和 xmake。

## 环境要求

- 需要 C++20，并且编译器支持别名模板的类模板实参推导（P1814R0），这样才能写 `fxstr::fixed_string s = "abc";`。
- 编译器最低版本：GCC 13.1、Clang 19.1、MSVC 19.27、Apple Clang 17.0。
- `std::format` 支持是可选的：没有可用的 `<format>` 时，其他功能不受影响。

## 安装与引入

### 直接使用头文件

将 `include/fixed_string.hpp` 放入项目，再把所在目录加入包含路径：

```cpp
#include <fixed_string.hpp>
```

许可证要求分发时保留完整条款和声明，请把 `LICENSE` 和 `COPYRIGHT` 与头文件一起分发。

### CMake

用 `FetchContent` 引入：

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.2.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

已经拿到源码时，也可以用 `add_subdirectory(path/to/fxstr)`，之后同样链接 `fxstr::fxstr`。

如果希望先安装再使用：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cmake --install build --prefix path/to/prefix
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(app PRIVATE fxstr::fxstr)
```

安装还会附带 `fxstr.pc`，可以用 `pkg-config --cflags fxstr` 获取包含路径。

### xmake

直接把头文件目录加入项目：

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

## 快速上手

```cpp
#include <fixed_string.hpp>

#include <string>
#include <string_view>

// 编译期字符串，可以直接作为模板参数。
constexpr fxstr::fixed_string greeting = "hello";
static_assert(greeting == "hello");
static_assert(greeting.size() == 5);

// 用 consteval 在编译期检查内容。
template <fxstr::fixed_string Path>
consteval bool is_api_path() {
    return Path.starts_with("/api/");
}
static_assert(is_api_path<"/api/users">());

int main() {
    const std::string input = "world";
    const fxstr::fixed_string<5> name(input.begin(), input.end());
    const std::string_view view = name;  // 隐式转换
    return view == "world" ? 0 : 1;
}
```

## 典型场景

### 单位符号

把单位符号放进类型，写错符号就无法通过编译：

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
static_assert(kilometre::scale == 1000);
```

### 编译期 HTTP 请求行解析

组合 `find`、`substr` 和 `starts_with`，可以在编译期检查请求行格式：

```cpp
#include <cstddef>
#include <fixed_string.hpp>

template <fxstr::fixed_string Request>
struct request_line {
    static constexpr std::size_t npos = fxstr::fixed_string<0>::npos;

    static constexpr std::size_t method_end = Request.find(' ');
    static constexpr std::size_t path_end =
        method_end == npos ? npos : Request.find(' ', method_end + 1);

    static constexpr auto verb = Request.template substr<0, method_end == npos ? 0 : method_end>();
    static constexpr auto path = Request.template substr<
        method_end == npos ? 0 : method_end + 1,
        (method_end == npos || path_end == npos) ? 0 : path_end - method_end - 1>();
    static constexpr auto version = Request.template substr<path_end == npos ? 0 : path_end + 1>();

    static constexpr bool valid =
        method_end != npos && path_end != npos && path.starts_with('/') &&
        (verb == "GET" || verb == "POST" || verb == "PUT" || verb == "DELETE") &&
        (version == "HTTP/1.1" || version == "HTTP/2");
};

using get_user = request_line<"GET /users/42 HTTP/1.1">;
static_assert(get_user::valid);
static_assert(get_user::verb == "GET");
static_assert(get_user::path == "/users/42");
static_assert(get_user::version == "HTTP/1.1");

static_assert(!request_line<"GET /users/42">::valid);          // 缺少版本
static_assert(!request_line<"FETCH /users HTTP/1.1">::valid);  // 不支持的方法
static_assert(!request_line<"GET users HTTP/1.1">::valid);     // 路径不以 '/' 开头
static_assert(!request_line<"POST /orders HTTP/1.0">::valid);  // 不支持的版本
```

在模板内部调用成员模板时，要写 `Request.template substr<...>()`。

### 运行期命令分派

运行期读到的命令可以放进无序表，直接用固定长度字符串作为键：

```cpp
#include <fixed_string.hpp>

#include <iostream>
#include <iterator>
#include <string_view>
#include <unordered_map>

using command = fxstr::fixed_string<4>;

constexpr command ping = "PING";
constexpr command size = "SIZE";
constexpr command quit = "QUIT";

struct route {
    std::string_view action;
    int status;
};

const std::unordered_map<command, route> routes{
    {ping, {"reply with pong", 200}},
    {size, {"report the payload size", 200}},
    {quit, {"close the session", 204}},
};

void dispatch(std::istream& input) {
    const command verb{std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>()};
    if (const auto it = routes.find(verb); it != routes.end()) {
        std::cout << it->second.action << '\n';
    }
}
```

完整示例见 `examples/`。

## 常用操作

### 构造与截取

```cpp
constexpr fxstr::fixed_string<5> a = "hello";
constexpr fxstr::fixed_string<3> b{'a', 'b', 'c'};

std::string source = "world";
fxstr::fixed_string<5> c(source.begin(), source.end());

constexpr auto part = a.substr<1, 3>();  // "ell"
static_assert(part == "ell");
```

长度必须与模板参数一致。不同长度是不同类型，不能直接把 `fixed_string<5>` 当作 `fixed_string<4>` 使用；可以用 `substr` 截取，或按目标长度重新构造。

### 容量与访问

```cpp
constexpr fxstr::fixed_string word = "word";
static_assert(word.size() == 4);
static_assert(!word.empty());
static_assert(word[0] == 'w');
static_assert(word.front() == 'w');
static_assert(word.back() == 'd');
static_assert(word.view() == "word");
```

`size()`、`length()`、`max_size()` 返回固定长度，`empty()` 判断是否为空。`data()` 和 `c_str()` 返回以 `'\0'` 结尾的字符指针，`view()` 返回 `std::basic_string_view`，也可以隐式转换为 `std::string_view`。`at()` 在越界时抛出 `std::out_of_range`；禁用异常时会终止进程。

### 拼接

```cpp
constexpr auto request = fxstr::concat("GET", " ", "/index");
static_assert(request == "GET /index");

constexpr fxstr::fixed_string<5> left = "hello";
constexpr fxstr::fixed_string<1> right = "!";
static_assert(left + right == "hello!");
static_assert(left + "!" == "hello!");
```

`concat` 可以把多个字符串、字符数组和单个字符合并成一个结果。只要参数中有字符数组，调用就必须发生在编译期。

### 查找与比较

```cpp
constexpr fxstr::fixed_string path = "/api/users/42";
static_assert(path.starts_with("/api/"));
static_assert(path.contains("users"));
static_assert(path.find("/users") == 4);
static_assert(path.ends_with("42"));

constexpr fxstr::fixed_string<3> abc = "abc";
constexpr fxstr::fixed_string<4> abcd = "abcd";
static_assert(abc < abcd);
static_assert(abc == "abc");
```

还可以使用 `rfind()`、`compare()`、`starts_with()`、`ends_with()` 和 `contains()`。字符串按内容比较，比较规则与 `std::string_view` 一致。

### 哈希、格式化与输出

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <unordered_map>

constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;
counts[name] = 1;

std::cout << name << '\n';                 // 直接输出
std::cout << std::format("{:>8}", name) << '\n';  // "   fxstr"
```

`std::hash` 与对应 `std::string_view` 的特化兼容，所以 `fixed_string` 可以直接作为无序容器的键。`std::format` 仅在标准库提供 `<format>` 时可用；如果用 fmt 库，请传 `.view()`，例如 `fmt::format("{}", name.view())`。

### 其他字符类型

`fxstr` 提供 `fixed_wstring`、`fixed_u8string`、`fixed_u16string` 和 `fixed_u32string`，用法与 `fixed_string` 相同：

```cpp
constexpr fxstr::fixed_wstring wide = L"wide";
static_assert(wide == L"wide");
```

## 常见问题

**为什么 `fxstr::fixed_string<3> a = "abcd";` 不能编译？**

因为长度是类型的一部分，字面量的长度必须正好匹配。需要用 `<4>`，或者从更长的字符串中截取。

**为什么运行期字符串不能直接和字面量比较或拼接？**

按 P3094R6 的约束，凡是接收字符数组的构造、比较和拼接重载（包括 `concat`）都是 `consteval`，没有运行期版本。两个运行期对象之间仍然可以互相比较或拼接；也可以先调用 `view()` 再与字面量比较。

```cpp
fxstr::fixed_string<3> word = "abc";
// word == "abc";          // 编译错误：word 不是常量表达式
if (word.view() == "abc") { /* ... */ }  // 可以
```

**MSVC 下 `fxstr::fixed_string{'a', 'b', 'c'}` 推导失败？**

MSVC 目前无法从逐字符形式推导长度，请写成 `fxstr::fixed_string<3>{'a', 'b', 'c'}`。从字面量初始化和用迭代器构造不受影响。

**如何关闭前置条件检查？**

定义 `FXSTR_NO_CHECKS` 会把前置条件检查编译掉，之后违反前置条件就是未定义行为；也可以用 `FXSTR_ASSERT` 替换默认断言处理。请在整个项目中统一使用相同的 `FXSTR_*` 设置。`at()` 的越界处理不受 `FXSTR_NO_CHECKS` 影响。

**为什么不能用 `std::from_range` 构造？**

当前版本面向 C++20，不提供 C++23 的 `std::from_range` 构造。运行期输入可以先用迭代器区间构造。

## 从源码构建与测试

CMake 会构建库、测试和示例；作为子目录引入时，测试和示例默认关闭。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

也可以用 xmake：

```bash
xmake f -y -m release
xmake build -y fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake test -y
```

`-DFXSTR_BUILD_TESTS=OFF` 和 `-DFXSTR_BUILD_EXAMPLES=OFF` 可以分别跳过测试与示例。

## 许可证

本项目采用 [MIT + No Capture License 1.1（MITNC-1.1）](LICENSE)。这是源码可得（source-available）许可，不是 OSI 认可的开源许可；除许可证中定义的“被排除方”外，允许商业使用、修改和再分发。具体权利义务以 [LICENSE](LICENSE) 为准。

分发代码时，请保留 `LICENSE`、`COPYRIGHT` 以及源码中的版权和 `Rights-Reserved` 声明。
