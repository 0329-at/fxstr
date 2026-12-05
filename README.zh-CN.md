# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20%2B-blue.svg)](#环境要求)

[English](README.md) | **简体中文**

`fxstr` 是一个 C++20 起可用的、零依赖、仅头文件的**定长字符串**。长度是类型的一部分，
因此可以直接作为非类型模板参数；构造、拼接、比较和取子串都可在常量求值阶段完成。
接口遵循 [P3094R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3094r6.html)
（`std::basic_fixed_string`）。

```cpp
#include <fixed_string.hpp>

// 地址是类型的一部分：整个校验在编译期完成。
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

constexpr fxstr::fixed_string dns = "10.0.0.1";   // fxstr::fixed_string<8>：长度自动推导
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
```

协议名、IP 地址、命令名里写错一个字符会直接变成编译错误，不需要任何运行期解析器。

## 设计目标

- **零依赖** — 单个头文件，只用标准库。
- **长度进入类型** — 由初始化表达式自动推导；类型是 structural 的，可直接作模板参数。
- **常量求值优先** — 字面量构造/比较/拼接均为 `consteval`，与 P3094R6 完全一致。
- **始终以 `'\0'` 结尾** — `data()[size()]` 是 `'\0'`，`c_str()` 安全。
- **零堆分配** — 字符就在对象内部
  （`sizeof(fixed_string<N>) == N + 1`，满足 `std::is_trivially_copyable_v`）。
- **标准互操作** — 隐式 `std::string_view`、`std::hash`、`std::formatter`、迭代器、
  ranges、流输出。
- **运行期设施可选** — 支持 `-fno-exceptions` 编译；契约检查可以按需关闭，便于
  release 或嵌入式构建。

## 环境要求

库本身是单个头文件，只要求 **C++20**（concepts、ranges、`<=>`）。最低编译器版本：

| 编译器 | 最低版本 | 说明 |
| --- | --- | --- |
| GCC | **11.1** | `<format>` 需 GCC 13（可选，没有也能用） |
| Clang | **14.0** | `<format>` 需 libc++ 17 及以上 |
| MSVC | **19.30**（VS 2022 17.0） | 需 `/std:c++20` |
| Apple Clang | **15.0** | `<format>` 支持取决于 Xcode SDK |

`<format>` 与 `std::from_range` 是可选的：头文件通过特性宏探测，老标准库上只会少掉
这两项额外能力。异常同样可选：头文件可用 `-fno-exceptions`（MSVC `/EHs-c-`）编译，
此时 `at()` 越界会终止程序而不是抛异常。

从初始化表达式推导 `N`（`fxstr::fixed_string s = "abc";`）依赖别名模板的类模板实参
推导，GCC 11 与 Clang 14 尚未实现。头文件本身仍可在这些编译器上编译，只需显式写出
长度：`fxstr::fixed_string<3> s = "abc";`。

构建 demo、测试和示例还需要 [xmake](https://xmake.io) ≥ 2.9；库本身不依赖构建系统。
若编译器不满足 C++20，configure 阶段会给出可读的错误：

```text
error: fxstr requires C++20 or newer (concepts, ranges, three-way comparison)
```

## 配置

契约检查与版本信息可通过几个宏调整，全部可选：

| 宏 | 默认值 | 作用 |
| --- | --- | --- |
| `FXSTR_ASSERT(condition)` | `assert(condition)` | debug 构建里前置条件失败时的断言处理 |
| `FXSTR_NO_CHECKS` | 未定义 | 完全去掉契约检查；违反前置条件是未定义行为 |

```cpp
// 方式一：release 构建中去掉检查。
#define FXSTR_NO_CHECKS
#include <fixed_string.hpp>

// 方式二：把 debug 断言接到自己的处理器。
#define FXSTR_ASSERT(c) my_assert(c)
#include <fixed_string.hpp>
```

前置条件在常量求值阶段被违反是编译错误，运行期则直接终止。关闭异常后头文件仍可编译：
`at()` 越界改为终止进程。

版本既有宏也有 `std::string_view` 形式：

```cpp
static_assert(FXSTR_VERSION_MAJOR == 1 && FXSTR_VERSION_MINOR == 2);
std::cout << fxstr::version;   // "1.2.0"
```

## consteval 语义

字面量构造、比较、拼接都是 `consteval`（与 P3094R6 一致），必须在编译期求值。运行期
代码应拷贝一个编译期常量，或从迭代器区间构造。

```cpp
constexpr fxstr::fixed_string method = "GET";   // 可以：常量表达式
fxstr::fixed_string<3> runtime_method = method; // 可以：拷贝常量

// fxstr::fixed_string<3> bad = "GET";          // 错误：运行期调用 consteval
// runtime_method == "GET"                      // 错误：运行期 consteval 比较
if (runtime_method.view() == "GET") { /* ... */ } // 可以：按 std::string_view 比较
```

## 快速开始

把 `include/fixed_string.hpp` 拷进工程（或把 `include/` 加入头文件搜索路径）即可：

```cpp
#include <fixed_string.hpp>

#include <format>
#include <iostream>
#include <string_view>
#include <unordered_map>

int main() {
    // 1. 长度由字面量自动推导。
    constexpr fxstr::fixed_string protocol = "HTTP";

    // 2. 拼接后长度仍留在类型里：fixed_string<11>。
    constexpr auto header = protocol + "/1.1 " + "OK";
    static_assert(header == "HTTP/1.1 OK");

    // 3. 子串同样在编译期取。
    static_assert(header.substr<9, 2>() == "OK");

    // 4. 运行期互操作：string_view、format、unordered_map 键。
    std::string_view view = header;
    std::unordered_map<fxstr::fixed_string<11>, int> counters;
    ++counters[header];

    std::cout << std::format("{} | {} | view={} | count={}\n", header, header.size(), view,
                             counters.at(header));
}
```

输出：

```text
HTTP/1.1 OK | 11 | view=HTTP/1.1 OK | count=1
```

## 安装

### 直接拷贝头文件

```bash
git clone https://github.com/0329-at/fxstr.git
cp fxstr/include/fixed_string.hpp your_project/include/
```

### xmake

```lua
add_includedirs("path/to/fxstr/include")
-- 或者头文件库放在子目录时：
add_includedirs("third_party/fxstr/include")
```

也可以先安装到前缀目录，再在消费方引用：

```bash
xmake install -y fxstr --installdir=/your/prefix
```

### CMake（FetchContent）

```cmake
include(FetchContent)

FetchContent_Declare(
    fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG        v1.2.0)

FetchContent_MakeAvailable(fxstr)

target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

### CMake（已安装的包）

安装时会同时装好可重定位的 CMake 包（`fxstrConfig.cmake`、版本文件，以及给
pkg-config 用的 `fxstr.pc`）：

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/your/prefix
cmake --install build
```

```cmake
find_package(fxstr 1.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE fxstr::fxstr)
```

```bash
# pkg-config 用户
g++ -std=c++20 $(pkg-config --cflags fxstr) main.cpp
```

### vcpkg（overlay port）

仓库自带 port，不必等 vcpkg 注册表更新：

```bash
git clone https://github.com/0329-at/fxstr.git
vcpkg install fxstr --overlay-ports=./fxstr/ports
```

之后照常 `find_package(fxstr CONFIG REQUIRED)`。

### 直接给编译器参数

```bash
g++ -std=c++20 -Ipath/to/fxstr/include main.cpp
```

## API 一览

| 类别 | 成员 |
| --- | --- |
| 类型 | `basic_fixed_string<CharT, N>`、`fixed_string<N>`、`fixed_u8string`、`fixed_u16string`、`fixed_u32string`、`fixed_wstring` |
| 构造 | 逐字符（`'a', 'b', 'c'`）、字面量（`consteval`）、迭代器区间、范围（`std::from_range`）、拷贝 |
| 容量 | `size()`、`length()`、`max_size()`、`empty()`；也能当值用：`decltype(s)::size` |
| 元素访问 | `operator[]`、`at()`、`front()`、`back()` |
| 迭代 | `begin()`、`end()`、`cbegin()`、`cend()`、`rbegin()`、`rend()`、`crbegin()`、`crend()` |
| 转换 | `c_str()`、`data()`、`view()`、隐式 `operator std::string_view()` |
| 子串 | `substr<Pos, Count = N - Pos>()` *（扩展）* |
| 拼接 | `fixed + fixed`、`fixed + char`、`char + fixed`、`fixed + 字面量`、字面量 + `fixed` |
| 比较 | `==`、`!=`、`<`、`<=`、`>`、`>=`、`<=>`（与 `fixed_string` 及字符串字面量） |
| 流输出 | `operator<<` |
| 哈希 | `std::hash<basic_fixed_string<...>>` |
| 格式化 | `std::formatter<basic_fixed_string<...>>`（有 `<format>` 时可用） |

### 编译期属性

```cpp
constexpr fxstr::fixed_string s = "abc";
static_assert(s.size() == 3);          // size 是编译期常量
static_assert(s.size == 3);            // 也可以当值用
static_assert(!s.empty());
static_assert(s[0] == 'a');

static_assert(std::is_standard_layout_v<decltype(s)>);
static_assert(std::is_trivially_copyable_v<decltype(s)>);
static_assert(sizeof(s) == 4);         // 3 个字符 + 结尾 '\0'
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

### 运行期字符串

```cpp
std::optional<fxstr::fixed_string<4>> to_fixed(std::string_view text) {
    if (text.size() != 4) return std::nullopt;
    return fxstr::fixed_string<4>(text.begin(), text.end());
}
```

## 从源码构建

```bash
# 配置。工程不假定任何工具链，请显式指定：
xmake f -c -y --toolchain=gcc      # 或 clang / msvc / mingw

# 默认只构建仅头文件的库目标。
xmake

# 构建并运行全部目标。
xmake build -y fxstr_demo fxstr_test \
    example_01_compile_time example_02_runtime example_03_interop
xmake run fxstr_demo
xmake run example_01_compile_time
xmake run example_02_runtime
xmake run example_03_interop

# 跑自测。
xmake test -y
```

`xmake project -k compile_commands` 可重新生成 `compile_commands.json`（每次构建也会自动
更新），clangd / clice 可据此获得完整补全。

## 与 P3094R6 的差异

| 主题 | fxstr | P3094R6 |
| --- | --- | --- |
| 字面量构造 / 比较 / 拼接 | `consteval` | `consteval` |
| 子串 | 提供 `substr<Pos, Count>()` | 未提供 |
| `<format>` 支持 | 用特性宏探测 | 始终提供 |

唯一的功能性扩展是 `substr`，其余与提案保持一致。

## 目录结构

```text
.
├── include/fixed_string.hpp    # 库本体（单头文件）
├── src/main.cpp                # demo：编译期 IPv4 解析
├── test/main.cpp               # 自测（编译期 + 运行期断言）
├── examples/                   # 三个可独立编译的小例子
├── ci/                         # CI 使用的消费方工程与头文件检查
├── cmake/                      # CMake 包配置与 pkg-config 模板
├── ports/fxstr/                # vcpkg overlay port
├── CMakeLists.txt              # CMake INTERFACE 目标（FetchContent 与安装包）
├── xmake.lua                   # 构建系统：库、demo、测试、示例
├── CHANGELOG.md
├── LICENSE
└── COPYRIGHT
```

## 许可证

MIT — 见 [LICENSE](LICENSE)。Copyright (c) 2026 0329-at。
