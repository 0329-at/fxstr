# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[English](README.md) | **简体中文**

零依赖、`header-only`（仅头文件）的 C++20 库，提供 P3094R6 的 `fixed_string` 接口。容量是类型的一部分，因此字符串可以作为 `NTTP`（非类型模板参数）传入并在编译期校验。

本文按上手与理解组织，逐成员 API 参考见 `README.md`。

## 目录

- [为什么需要它](#为什么需要它)
- [快速开始](#快速开始)
- [典型场景](#典型场景)
- [设计要点](#设计要点)
- [API 速查](#api-速查)
- [常见坑](#常见坑)
- [构建与测试](#构建与测试)
- [项目结构](#项目结构)
- [许可证](#许可证)

## 为什么需要它

C++20 的 `NTTP` 要求参数是 `structural type`（结构化类型），而现成的字符串类型都不合适：

- `const char*` 不行：标准禁止指针类型的 `NTTP` 指向字符串字面量；另外字面量地址由实现决定，跨编译单元可能不一致。
- `std::array<char, N>` 每个长度一个类型，还要自己处理结尾的 `'\0'` 与比较。
- `std::string_view` 要等 C++26 的 P3861R1，且等价性按指针而非内容。

那为什么不直接做成 view：

- 16 字节比小字符串本身还大；
- 拼接与子串的结果有悬垂风险；
- `NTTP` 等价性会按地址比较。

结论：`fixed_string` 是长度进类型、内容按值比较、可当模板参数的字符串。

## 快速开始

### 安装

#### 直接复制头文件

```cpp
// 把 path/to/fxstr/include 加入包含路径，然后：
#include <fixed_string.hpp>
```

#### xmake

```lua
add_includedirs("path/to/fxstr/include", { public = true })
```

#### CMake（FetchContent）

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.0.1)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

`concat` 需要 1.1.0，标签发布前请用 `GIT_TAG main` 或本地路径。

#### 已安装的包（`find_package`）

```cmake
find_package(fxstr 1.0 CONFIG REQUIRED)
target_link_libraries(app PRIVATE fxstr::fxstr)
```

#### vcpkg（`overlay port`，本地覆盖端口）

```bash
vcpkg install fxstr --overlay-ports=ports
```

#### pkg-config

```bash
c++ -std=c++20 app.cpp $(pkg-config --cflags fxstr)
```

### 第一个例子

用 `consteval`（立即函数）在编译期校验 IPv4：

```cpp
#include <cstdint>
#include <fixed_string.hpp>

template <fxstr::fixed_string Address>
consteval bool is_valid_ipv4()
{
    std::size_t parts = 0;
    std::size_t digits = 0;
    std::uint32_t value = 0;

    for (char c : Address.view()) {
        if (c == '.') {
            if (digits == 0 || value > 255) return false;
            ++parts;
            digits = 0;
            value = 0;
        } else if (c >= '0' && c <= '9') {
            if (digits == 3) return false;                  // 超过三位数字
            if (digits != 0 && value == 0) return false;    // 前导零
            value = value * 10 + static_cast<std::uint32_t>(c - '0');
            ++digits;
        } else {
            return false;
        }
    }
    return parts == 3 && digits != 0 && value <= 255;
}

constexpr fxstr::fixed_string dns = "10.0.0.1";
static_assert(is_valid_ipv4<dns>());
static_assert(!is_valid_ipv4<"192.168.1.256">());
static_assert(!is_valid_ipv4<"192.168.01.1">());
```

### 环境要求

长度由初始化表达式推导（`fxstr::fixed_string s = "abc";`），依赖 `alias template`（别名模板）的 CTAD（类模板实参推导，P1814R0）。首个实现该特性的版本即最低要求：

| 编译器 | 最低版本 |
| ------ | -------- |
| GCC | 13.1 |
| Clang | 19.1 |
| MSVC | 19.27（VS 2019 16.7） |
| Apple Clang | 17.0（Xcode 16.3） |

`std::format` 支持是可选的，标准库提供 `<format>` 时启用，否则不声明 `std::formatter`（格式化器）特化；MSVC 19.27（及目前所有已发布版本）的逐字符形式无法推导长度。细节见「常见坑」。

## 典型场景

## 设计要点

## API 速查

## 常见坑

## 构建与测试

## 项目结构

## 许可证
