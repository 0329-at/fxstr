<!-- SPDX-License-Identifier: LicenseRef-MITNC-1.1 -->
<!-- Copyright (c) 2026 0329-at -->
# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License: MITNC-1.1](https://img.shields.io/badge/License-MITNC--1.1-red.svg)](LICENSE)

[English](README.md) | **简体中文**

零依赖、`header-only`（仅头文件）的 C++20 库，提供 P3094R6 的 `fixed_string` 接口。长度是类型的一部分，字符串可以作为 `NTTP`（非类型模板参数）传入并在编译期校验。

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

- 16 字节（64 位平台）比小字符串本身还大；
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

#### CMake

```cmake
include(FetchContent)
FetchContent_Declare(fxstr
    GIT_REPOSITORY https://github.com/0329-at/fxstr.git
    GIT_TAG v1.1.0)
FetchContent_MakeAvailable(fxstr)

target_link_libraries(app PRIVATE fxstr::fxstr)
```

`add_subdirectory(path/to/fxstr)` 的用法相同。`cmake --install` 之后，用 `find_package(fxstr 1.0 CONFIG REQUIRED)` 引入同一个 `fxstr::fxstr` 目标；安装同时提供 `fxstr.pc`，供 pkg-config 使用。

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

长度由初始化表达式推导（`fxstr::fixed_string s = "abc";`），依赖 `alias template`（别名模板）的 CTAD（类模板实参推导，P1814R0）。该特性的版本即最低要求：

| 编译器 | 最低版本 |
| ------ | -------- |
| GCC | 13.1 |
| Clang | 19.1 |
| MSVC | 19.27（VS 2019 16.7） |
| Apple Clang | 17.0（Xcode 16.3） |

`std::format` 支持是可选的：标准库提供 `<format>` 时启用，否则不声明 `std::formatter`（格式化器）特化；示例的输出用 fmt 格式化，不要求标准库提供 `<format>`。MSVC 19.27（及目前所有已发布版本）的逐字符形式无法推导长度。细节见「常见坑」。

## 典型场景

### 单位符号

把符号作为 `NTTP` 写进类型，写错符号就无法通过编译：

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
```

### HTTP 请求行编译期解析

用 `find` 与 `substr<Pos, Count>()` 把 HTTP 请求行的格式约束从运行期挪到编译期：`substr` 的 `Pos` 与 `Count` 是模板参数，结果类型自带长度；在依赖模板里调用成员模板要写 `.template substr<...>()`。

```cpp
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

### 运行期命令分派

运行期才确定的命令用 `fixed_string<4>` 做键：`std::hash` 与 `std::string_view` 共用实现，内容相同的字符串哈希值相同，因此可以直接放进 `std::unordered_map`。运行期用迭代器构造，构造函数接受 `single-pass input iterator` 与 `sentinel`，边复制边检查长度。

```cpp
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

void dispatch(std::istream& input)
{
    const command verb{std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>()};
    if (const auto it = routes.find(verb); it != routes.end()) {
        fmt::println("{}", it->second.action);
    }
}
```

## 设计要点

### 类型与约束

`basic_fixed_string<CharT, N>` 把 `N` 个字符和一个结尾的 `'\0'` 直接存在对象里：

| 性质 | 约束 |
| ---- | ---- |
| `data_` | 公开且是唯一数据成员（`structural type` 要求成员公开） |
| 尺寸 | `sizeof(basic_fixed_string<CharT, N>) == N + 1` |
| 拷贝 | `trivially copyable`（可平凡复制），拷贝就是字节复制 |
| 布局 | `standard layout`（标准布局） |
| 默认构造 | 除 `fixed_string<0>` 外没有默认构造函数（`fixed_string<0>` 的空参数包调用落到逐字符构造函数） |
| 可变性 | 只读：没有修改字符的成员函数，迭代器只能读（`iterator` 就是 `const CharT*`） |
| 值语义 | 每次拷贝互相独立 |
| 分配 | 不能直接 `new`：类内删除了 `operator new` 与 `operator new[]`；对象仍可放进标准容器，也可用 `std::construct_at` 或 placement new 在已有存储上构造 |


### 编译期语义与 `consteval` 边界

与 P3094R6 一致，字面量构造函数与接收字面量的运算符（`+`、`==`、`<=>`）都是 `consteval`，因此调用要求实参是常量表达式。用字面量构造运行期对象是允许的（`a{"abc"}` 与 `b("abc")` 都能编译），真正编译失败的是用运行期对象去拼字面量或比字面量，报错为 `call to consteval function ... is not a constant expression`：

```cpp
fxstr::fixed_string<3> a{"abc"};   // 可以：字面量使 consteval 调用成为常量表达式
fxstr::fixed_string<3> b("abc");   // 可以

void f(fxstr::fixed_string<3> runtime_value)
{
    auto bad = runtime_value + "de";         // 错误：consteval 调用不是常量表达式
    bool bad2 = runtime_value == "abc";      // 错误：同上
    bool ok = runtime_value.view() == "abc"; // 可以：通过 view() 比较
}
```

运行期可用的写法：用迭代器对构造、先有 `constexpr` 常量再拷贝、通过 `view()` 比较。

### 单遍构造与 `concat`

链式的 `operator+` 每一步都会把已有的全部字符拷进新值，总拷贝量随链长平方增长。`concat` 一次遍历把各部分直接拼进结果，总拷贝量随总字符数线性增长。

```cpp
template <class... Parts>
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string 与单字符参数
template <class... Parts>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // 参数含字符数组时
```

- 参数可以是 `fixed_string`、字符数组（字符串字面量或数组变量）或单个字符，字符须属于受支持的字符类型（`char`、`wchar_t`、`char8_t`、`char16_t`、`char32_t`），所有参数必须是同一字符类型，且至少有一个参数。
- 其他标量类型、指针以及非字符类型的数组或 `fixed_string` 会被拒绝。
- 结果是 `basic_fixed_string<CharT, total>`（字符类型为 `char` 时即 `fixed_string`），长度是各部分长度之和，在编译期算好。
- 参数含字符数组时走 `consteval` 重载，与 `operator+` 的字面量重载一致，要求每个数组部分以 NUL 结尾。

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```

### 契约检查

前置条件由 `FXSTR_ASSERT` 配置；定义 `FXSTR_NO_CHECKS` 会把检查完全去掉：

| 宏 | 默认值 | 作用 |
| -- | ------ | ---- |
| `FXSTR_ASSERT` | `assert` | 运行期前置条件不满足时调用。 |
| `FXSTR_NO_CHECKS` | 未定义 | 完全去掉检查，前置条件不满足即未定义行为。 |

不要求异常支持：启用异常时 `at()` 抛出 `std::out_of_range`，否则调用 `std::abort()`。常量求值期间违反前置条件是编译错误，运行期则终止进程。

### 与 P3094R6 的差异

在 P3094R6 的基础上，fxstr 提供下表所列的扩展；其中非成员 `swap` 通过 ADL（参数依赖查找）找到。

| 特性 | fxstr | P3094R6 |
| ---- | ----- | ------- |
| `substr<Pos, Count>` | 提供 | 不提供 |
| 查找函数 | 提供 | 不提供 |
| `concat(...)` | 提供 | 不提供 |
| `npos` | 提供 | 不提供 |
| 非成员 `swap`（ADL） | 提供 | 不提供 |
| `char8_t`、`char16_t`、`char32_t` 的流输出 | 专门的 `static_assert` 诊断 | 不提供 |
| 契约检查（`FXSTR_ASSERT`、`FXSTR_NO_CHECKS`） | 提供，可配置 | 只规定未定义行为 |

字面量构造、比较与拼接在两者中都是 `consteval`，并且两者都依赖 `alias template` 的 CTAD。

## API 速查

按用途分为 11 组，每组只列关键签名；`fixed_string<N>` 是 `basic_fixed_string<char, N>` 的 `alias template`，其他字符类型的别名同理。

### 构造

逐个字符、`consteval` 字面量、迭代器对；长度可由字面量推导（`alias template` 的 CTAD）。

```cpp
constexpr explicit basic_fixed_string(Chars... chars) noexcept;     // 逐个字符，正好 N 个
consteval basic_fixed_string(const CharT (&text)[N + 1]) noexcept;  // 字面量，仅常量表达式
constexpr basic_fixed_string(It first, S last);                     // 迭代器对，长度须恰好为 N
```

```cpp
std::string_view input = "runtime";
fxstr::fixed_string<7> text(input.begin(), input.end());
```

```cpp
constexpr fxstr::fixed_string<3> tag{'g', 'e', 't'};
constexpr fxstr::fixed_string<3> copy = tag;
const std::string source = "abc";
const fxstr::fixed_string<3> from_iterators(source.begin(), source.end());
```

### 容量

`size`、`length`、`max_size`、`empty` 是静态数据成员（`std::integral_constant` / `std::bool_constant`），既能当值用也能当调用，`s.size` 与 `s.size()` 都行。

```cpp
static constexpr std::integral_constant<size_type, N> size, length, max_size;
static constexpr std::bool_constant<N == 0> empty;
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.size == 5);
static_assert(fxstr::fixed_string<0>::empty);
```

### 元素访问

读取单个字符；`operator[]` 不抛异常，违反前置条件由契约检查处理（默认终止，`FXSTR_NO_CHECKS` 下为未定义行为）。

```cpp
constexpr const_reference operator[](size_type pos) const;  // 前置条件 pos < N，由契约检查处理（默认终止）
constexpr const_reference at(size_type pos) const;          // 越界抛 std::out_of_range
constexpr const_reference front() const;                    // 前置条件：非空
constexpr const_reference back() const;                     // 前置条件：非空
```

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(tag[1] == 'e');
static_assert(tag.front() == 'g');
static_assert(tag.back() == 't');
```

### 迭代器

`iterator` 与 `const_iterator` 是同一个类型，都是 `const CharT*`：只能读，不能通过迭代器修改字符。字符连续存放，`begin()` 指向 `data()`，`end()` 指向 `data() + N`，所以支持随机访问，也能用于 `ranges for` 和标准算法。

```cpp
constexpr const_iterator begin() const noexcept;            // 另有 end / cbegin / cend
constexpr const_reverse_iterator rbegin() const noexcept;   // 另有 rend / crbegin / crend
```

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(*tag.begin() == 'g');
for (char c : tag) {
    // g、e、t
}
```

### 数据与视图

暴露底层字符数组与 `std::basic_string_view`；`data()[N] == '\0'` 恒成立。

```cpp
constexpr const_pointer data() const noexcept;                      // data()[N] == '\0'
constexpr const_pointer c_str() const noexcept;
constexpr std::basic_string_view<CharT> view() const noexcept;
constexpr operator std::basic_string_view<CharT>() const noexcept;  // 隐式转换
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.view() == "fxstr");
std::string_view borrowed = name;
```

### 子串

`substr<Pos, Count>()` 的 `Pos` 与 `Count` 都是模板参数，结果类型自带长度，越界在编译期检查（`Pos <= N`、`Pos + Count <= N`）。

```cpp
template <size_type Pos = 0, size_type Count = N - Pos>
constexpr basic_fixed_string<CharT, Count> substr() const noexcept;
```

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
constexpr auto verb = request.substr<0, 3>();   // fxstr::fixed_string<3>
constexpr auto path = request.substr<4>();      // fxstr::fixed_string<6>
static_assert(verb == "GET");
static_assert(path == "/index");
```

### 查找

全部转发到 `std::basic_string_view` 的同名操作，`npos` 与其值相同。

```cpp
static constexpr size_type npos = static_cast<size_type>(-1);
constexpr bool starts_with(std::basic_string_view<CharT> prefix) const noexcept;  // 另有 CharT 重载与 ends_with / contains
constexpr size_type find(std::basic_string_view<CharT> needle, size_type pos = 0) const noexcept;  // 另有 CharT 重载；rfind 默认 pos = npos
constexpr int compare(std::basic_string_view<CharT> other) const noexcept;
```

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
static_assert(request.starts_with("GET"));
static_assert(request.ends_with("dex"));
static_assert(request.contains('/'));
static_assert(request.find('/') == 4);
static_assert(request.rfind('.') == fxstr::fixed_string<11>::npos);
```

```cpp
constexpr fxstr::fixed_string url = "https://example.com/index.html";

static_assert(url.starts_with("https://"));
static_assert(url.ends_with(".html"));
static_assert(url.find("example") == 8);
static_assert(url.substr<8, 7>() == "example");
```

### 拼接

`operator+` 有五个重载、`concat` 有两个；结果长度在编译期算好，接收字面量或字符数组的重载是 `consteval`。

```cpp
template <std::size_t N2>
constexpr basic_fixed_string<CharT, N + N2> operator+(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
constexpr basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string&, CharT) noexcept;  // 字符在左另有重载
template <std::size_t N2>
consteval basic_fixed_string<CharT, N + N2 - 1> operator+(const basic_fixed_string&, const CharT (&rhs)[N2]) noexcept;  // 字面量在左另有重载
template <class... Parts> [[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string 与单字符
template <class... Parts> [[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // 参数含字符数组
```

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(verb + suffix == "GET /index");
static_assert(verb + " /index" == "GET /index");   // consteval 重载
static_assert('#' + verb == "#GET");
```

```cpp
constexpr fxstr::fixed_string method = "GET";
constexpr fxstr::fixed_string path = "/users/42";
constexpr auto request_line = method + ' ' + path;
static_assert(request_line == "GET /users/42");
```

### 比较

`operator==` 与 `operator<=>` 支持不同长度之间比较，排序按字典序；与字面量的重载是 `consteval`。

```cpp
template <std::size_t N2>
constexpr bool operator==(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
template <std::size_t N2>
constexpr auto operator<=>(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
template <std::size_t N2>
consteval bool operator==(const basic_fixed_string&, const CharT (&rhs)[N2]) noexcept;  // operator<=> 同理
```

```cpp
constexpr fxstr::fixed_string<3> a = "abc";
constexpr fxstr::fixed_string<4> b = "abcd";
static_assert(a < b);
static_assert(a == "abc");
```

### 哈希、格式化与流输出

`std::hash` 与 `std::string_view` 共用实现，内容相同的字符串可以直接作无序容器的键；标准库提供 `<format>` 时声明 `std::formatter`，`operator<<` 始终提供。

```cpp
template <class CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>> : std::hash<std::basic_string_view<CharT>> {};

template <class CharT, std::size_t N>
struct std::formatter<fxstr::basic_fixed_string<CharT, N>, CharT>
    : std::formatter<std::basic_string_view<CharT>, CharT> {};  // 存在 <format> 时

friend std::basic_ostream<CharT>& operator<<(std::basic_ostream<CharT>& os,
                                             const basic_fixed_string& str);
```

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;   // 哈希与相等比较
std::cout << name << '\n';                                // operator<<
std::format("{:>8}", name);                               // "   fxstr"
```

```cpp
std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
```

### 交换

成员 `swap` 与非成员 `swap`（ADL）原地交换字符，两个字符串的类型必须相同。

```cpp
constexpr void swap(basic_fixed_string& other) noexcept;
template <class CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept;
```

```cpp
constexpr fxstr::fixed_string<3> left_source = "abc";
constexpr fxstr::fixed_string<3> right_source = "xyz";
fxstr::fixed_string<3> left = left_source;
fxstr::fixed_string<3> right = right_source;
left.swap(right);   // left == "xyz"
```

## 常见坑

1. `consteval` 调用要求实参是常量表达式：用字面量构造运行期对象没问题（`fxstr::fixed_string<3> a{"abc"};` 可以编译），但用运行期对象拼字面量或比字面量（`a + "de"`、`a == "abc"`）会报 `call to consteval function ... is not a constant expression`；改用 `view()` 比较，或先有 `constexpr` 常量再拷贝。
2. MSVC 19.27 及目前所有已发布版本的逐字符形式（`fxstr::fixed_string{'a', 'b'}`）都无法推导长度，只能显式给出（`fxstr::fixed_string<2>{'a', 'b'}`）；GCC 与 Clang 对字面量与逐字符两种写法都能推导。
3. 不同长度是不同类型：`fixed_string<3>` 不能直接传给需要 `fixed_string<4>` 的形参；需要其他长度时，用字面量构造目标长度，从更长的字符串用 `substr<Pos, Count>()` 截取，或用迭代器对从运行期输入范围构造。
4. 定义 `FXSTR_NO_CHECKS` 后违反前置条件是未定义行为：例如长度 3 的字符串调用 `operator[](5)` 不再触发检查，直接越界访问（`at()` 的越界处理不受该宏影响，仍抛 `std::out_of_range` 或终止进程）。
5. `concat` 要求所有参数同一字符类型，且拒绝标量、指针，以及非字符类型的数组或 `fixed_string`。

## 构建与测试

测试使用 GoogleTest，示例用 fmt 输出；两者都由 xmake 通过 `add_requires` 自动安装：

```bash
xmake f -y                        # Windows 上没有 MSVC 时改用 xmake f -p mingw -y
xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch
xmake run example_02_http_request
xmake test
```

测试与示例目标是 opt-in 的，直接运行 `xmake` 只构建库本身。

CMake 构建的是同一套测试与示例。GoogleTest 1.17.0 与 fmt 12.2.1 优先用 `find_package` 找到的系统包，找不到时由 `FetchContent` 拉取固定版本：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/example_02_http_request
```

`-DFXSTR_BUILD_TESTS=OFF` 或 `-DFXSTR_BUILD_EXAMPLES=OFF` 可以跳过对应部分；两者在顶层构建中默认开启，作为子目录引入时默认关闭。CTest 会运行 GoogleTest 测试二进制和 `test/negative/`。`cmake --install build` 安装头文件、CMake 包配置与 `fxstr.pc`。

运行单个测试套件：

```bash
xmake run fxstr_test --gtest_filter='Search.*'
```

| 文件 | 覆盖内容 |
| ---- | -------- |
| `test/construction_test.cpp` | 构造函数与 `deduction guide`（推导指引） |
| `test/access_test.cpp` | 容量、元素访问、迭代器、子串 |
| `test/search_test.cpp` | `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare` |
| `test/search_differential_test.cpp` | 用随机输入把查找函数与 `std::string_view` 逐项对比 |
| `test/interop_test.cpp` | 拼接、比较、`swap`、哈希、格式化 |
| `test/spec_test.cpp` | P3094R6 要求的成员类型、容量成员与函数签名 |
| `test/concat_test.cpp` | `concat` 与 `operator+` 链的一致性 |

`test/negative/` 是一个独立的 CMake 脚本：其中每个片段都是必须编译失败的误用，只要有一个片段被接受，配置阶段就会失败。用 `cmake -S test/negative -B negative` 运行。

## 项目结构

```text
include/fixed_string.hpp   库本身
CMakeLists.txt             CMake 构建、测试、安装与包配置
cmake/                     CMake 包配置与 pkg-config 模板
test/                      GoogleTest 测试套件与负例编译测试
examples/                  单位符号、HTTP 请求行、运行期分发
ci/cmake-consumer/         CI 中验证已安装包的使用方工程
```

## 许可证

[MITNC-1.1](LICENSE)（MIT + No Capture）：除「被排除方」以外的任何人和实体，都享有 MIT 风格的宽松许可。「被排除方」指其受控集团用公开可得的第三方作品训练、后训练或委托训练通用或基础模型，随后又对该模型限制合法研究、却让自己的内部或特权模型不受同样限制（第 2(a)(i) 节），或只把前沿模型提供给排他性群体、却不让公众以实际可得且非歧视的公开条款获得同等能力（第 2(a)(ii) 节）的实体。由此失去的权利按第 2(e) 节的退出条款恢复。MITNC-1.1 是从 MIT 派生的 source-available 许可证，不是 OSI 认可的开源许可证。完整条款（含声明保留与向下传递要求）见 [LICENSE](LICENSE)。
