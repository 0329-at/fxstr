# fixed_string

[![CI](https://github.com/0329-at/fixed_string/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fixed_string/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%2B-blue.svg)](#环境要求)

[English](README.md) | **简体中文**

零依赖、仅头文件的 C++20 **定长字符串**。长度是类型的一部分，因此 `fixed_string`
可以直接作为非类型模板参数，构造、拼接、比较与取子串都能在编译期完成。接口遵循
[P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
（`std::basic_fixed_string`）。

```cpp
#include <fixed_string.hpp>

template <fxstr::fixed_string Name, int Id>
struct event { /* ... */ };

using boot = event<"boot", 1>;           // 长度自动推导：fixed_string<4>
constexpr auto greeting = "hello";       // fixed_string<5>
constexpr auto message = greeting + ", world"; // fixed_string<12>
static_assert(message == "hello, world");
```

## 特性

- **零依赖** —— 单个头文件，只用标准库。
- **编译期友好** —— 长度由初始化式推导；类型是 structural type，可直接作模板参数。
- **始终以 `'\0'` 结尾** —— `data()[size()]` 恒为 `'\0'`，`c_str()` 安全。
- **不分配堆内存** —— 字符就存放在对象内部（`sizeof(fixed_string<N>) == N + 1`）。
- **标准库互操作** —— 隐式 `std::string_view`、`std::hash`、`std::formatter`、
  迭代器、ranges、流输出一应俱全。
- **安全检查** —— 越界访问在常量求值阶段是编译错误，在 debug 运行时是断言失败。

## 环境要求

- 支持 concepts、ranges 与三路比较的 C++20 编译器：
  GCC ≥ 11、Clang ≥ 14、MSVC ≥ 19.30。
- 标准库提供 `<format>` 时自动启用 `std::formatter` 特化（GCC ≥ 13、libc++ ≥ 17、
  MSVC ≥ 19.30）；没有 `<format>` 时头文件仍可正常使用，只是不提供格式化。
- [xmake](https://xmake.io) ≥ 2.9 **仅**用于构建示例、测试与自检；
  库本身只有一个头文件，没有任何构建依赖。

编译器不支持 C++20 时，配置阶段会给出可读的错误：

```text
error: fixed_string requires C++20 or newer (concepts, ranges, three-way comparison)
```

## 快速开始

把 `include/fixed_string.hpp` 复制进工程，或把 `include/` 加入头文件搜索路径，然后：

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. 长度由字面量自动推导。
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. 可作为非类型模板参数。
    static_assert(protocol.size() == 4);

    // 3. 拼接结果的长度同样写在类型里：fixed_string<12>。
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 4. 子串也在编译期求值。
    static_assert(header.substr<9, 2>() == "OK");

    // 5. 运行期互操作：string_view、format、unordered_map 的键。
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<4>, int> counters;
    ++counters[protocol];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(protocol));
}
```

输出：

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## 构建、测试与运行

```bash
# 配置（自选本机已有的工具链，工程不假设任何编译器）。
xmake f -c -y --toolchain=gcc      # 也可用 clang / msvc / mingw

# 默认只构建仅头文件的库目标。
xmake

# 构建并运行全部目标。
xmake build -y fixed_string_demo fixed_string_test \
    example_01_compile_time example_02_runtime example_03_interop
xmake run fixed_string_demo
xmake run example_01_compile_time
xmake run example_02_runtime
xmake run example_03_interop

# 运行自检。
xmake test -y
```

`xmake project -k compile_commands` 可重新生成 `compile_commands.json`
（每次构建也会自动更新），clangd / clice 依赖它提供补全。

## 接入方式

### xmake

```lua
add_includedirs("path/to/fixed_string/include")
-- 若把仓库放在子目录：
add_includedirs("third_party/fixed_string/include")
```

### CMake

```cmake
include(FetchContent)
FetchContent_Declare(
    fixed_string
    GIT_REPOSITORY https://github.com/0329-at/fixed_string.git
    GIT_TAG        v1.0.0)
FetchContent_MakeAvailable(fixed_string)   # 目标名：fixed_string

target_link_libraries(my_app PRIVATE fixed_string)
```

### 直接使用编译器

```bash
g++ -std=c++20 -Ipath/to/fixed_string/include main.cpp
```

## API 一览

| 分类 | 成员 |
| --- | --- |
| 类型 | `basic_fixed_string<CharT, N>`、`fixed_string<N>`、`fixed_u8string`、`fixed_u16string`、`fixed_u32string`、`fixed_wstring` |
| 构造 | 字符包（`'a', 'b', 'c'`）、字符串字面量、迭代器区间、范围（`std::from_range`）、拷贝 |
| 容量 | `size()`、`length()`、`max_size()`、`empty()` —— 也可当值用：`decltype(s)::size` |
| 元素访问 | `operator[]`、`at()`、`front()`、`back()` |
| 迭代 | `begin()`、`end()`、`cbegin()`、`cend()`、`rbegin()`、`rend()`、`crbegin()`、`crend()` |
| 转换 | `c_str()`、`data()`、`view()`、隐式 `operator std::string_view()` |
| 子串 | `substr<Pos, Count = N - Pos>()` *（扩展）* |
| 拼接 | `fixed + fixed`、`fixed + char`、`char + fixed`、`fixed + 字面量`、`字面量 + fixed` |
| 比较 | 与 `fixed_string` / 字符串字面量的 `==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>` |
| 流输出 | `operator<<` |
| 哈希 | `std::hash<basic_fixed_string<...>>` |
| 格式化 | `std::formatter<basic_fixed_string<...>>`（标准库提供 `<format>` 时） |

### 编译期属性

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // size 是编译期常量
static_assert(s.size == 3);            // 也可以直接当值使用
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 个字符 + 结尾的 '\0'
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

### 运行期字符串

```cpp
std::optional<fxstr::fixed_string<4>> to_fixed(std::string_view text) {
    if (text.size() != 4) return std::nullopt;
    return fxstr::fixed_string<4>(text.begin(), text.end());
}
```

## 与 P3094R6 的差异

| 主题 | 本库 | P3094R6 |
| --- | --- | --- |
| 字面量相关运算 | `constexpr` | `consteval` |
| 子串 | 提供 `substr<Pos, Count>()` | 未提供 |
| `<format>` 支持 | 由 `__has_include(<format>)` 守护 | 始终可用 |

用 `constexpr` 代替 `consteval` 是为了运行期对象也能参与：`runtime_str == "abc"` 与
`runtime_str + "!"` 可以编译，而常量表达式依旧在编译期求值。

## 目录结构

```text
.
├── include/fixed_string.hpp    # 库本体（单头文件）
├── src/main.cpp                # 演示：编译期解析 IPv4 地址
├── test/main.cpp               # 自检（编译期 + 运行期）
├── examples/                   # 三个独立的小示例
├── xmake.lua                   # 构建系统：库、演示、测试、示例
├── .github/workflows/ci.yml    # GCC / Clang / MSVC CI
├── LICENSE
└── COPYRIGHT
```

## 许可证

MIT，详见 [LICENSE](LICENSE)。Copyright (c) 2026 0329-at。
