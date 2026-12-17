# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[English](README.md) | **简体中文**

一个零依赖 header-only 的 C++20 库，提供 P3094R6 的 `fixed_string` 接口。
容量是类型的一部分，因此字符串可以作为 NTTP 传入，并在 compile-time 校验。

从 C++23 起，这个类也能用在 freestanding 实现中。此时头文件不含 `<ostream>` 和
`<stdexcept>`，`at()` 不可用（提案标记为 freestanding-deleted），`operator<<` 与
`std::formatter` 特化也不声明。见 [Freestanding](#freestanding)。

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
19.30），否则不声明 `std::formatter` 特化。

MSVC 19.27 能从字符串字面量推导长度，但逐个传入字符时（`fixed_string{'a', 'b'}`）无法
推导。这是 MSVC 对 P1814R0 的实现缺口，目前所有已发布版本都是如此，在这些版本上只能
显式给出长度；GCC 与 Clang 两种写法都能推导。

配置阶段会运行一段 probe 代码，编译器不支持时直接报错并给出提示："fxstr requires C++20 with alias-template CTAD (GCC 13+, Clang 19+, MSVC 19.27+)"

### Freestanding

使用 `-ffreestanding` 与 C++23 时，库不依赖 hosted 环境设施；标准库从 C++23 起才向
freestanding 代码提供 `<string_view>` 等头文件。此时：

- `at()` 不可用，对应提案里的 `// freestanding-deleted` 标注；
- 不声明 `operator<<` 与 `std::formatter` 特化。

CI 会用 `-ffreestanding` 编译 `ci/freestanding-check.cpp` 来保证这一点。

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
    GIT_TAG v1.0.1)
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

任何 `fixed_string` 都可以作为 NTTP（non-type template parameter）：

```cpp
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");
```

运行期（runtime）才确定的字符串使用迭代器对或逐字符构造，因为字面量构造函数是 `consteval`：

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

格式化复用 `std::string_view` 的 formatter，宽度和对齐可直接使用：

```cpp
std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
```

## API

`basic_fixed_string<CharT, N>` 固定保存 `N` 个字符和结尾的 `'\0'`。所有成员函数都是
`constexpr`，不做 heap allocation，也没有虚函数。

```cpp
namespace fxstr {

template <class CharT, std::size_t N>
class basic_fixed_string;

template <std::size_t N> using fixed_string = basic_fixed_string<char, N>;
template <std::size_t N> using fixed_u8string = basic_fixed_string<char8_t, N>;
template <std::size_t N> using fixed_u16string = basic_fixed_string<char16_t, N>;
template <std::size_t N> using fixed_u32string = basic_fixed_string<char32_t, N>;
template <std::size_t N> using fixed_wstring = basic_fixed_string<wchar_t, N>;

}  // namespace fxstr
```

`size_type` 是 `std::size_t`，`difference_type` 是 `std::ptrdiff_t`。`iterator` 与
`const_iterator` 是同一类型：字符串创建后不可修改。

### 构造

```cpp
template <class... Chars>
    requires (std::same_as<Chars, CharT> && ...) && (sizeof...(Chars) == N)
constexpr explicit basic_fixed_string(Chars... chars) noexcept;

consteval basic_fixed_string(const CharT (&text)[N + 1]) noexcept;

template <std::input_iterator It, std::sentinel_for<It> S>
constexpr basic_fixed_string(It first, S last);

template <std::ranges::input_range R>
constexpr basic_fixed_string(std::from_range_t, R&& range);          // C++23
```

- **逐字符形式**：每个参数对应一个字符，数量必须等于 `N`。
- **字符串字面量**：`consteval`，字符在编译期复制，字面量长度必须等于 `N`。
- **迭代器对**：精确复制 `N` 个字符，接受 single-pass input iterator；precondition 是 range 长度恰好为 `N`。
- **Range**：`std::from_range` 版本，contract 相同，需要 C++23 的 range 支持。
- 拷贝构造与拷贝赋值由编译器生成，类型是 trivially copyable。

```cpp
constexpr fxstr::fixed_string<3> tag{'g', 'e', 't'};
constexpr fxstr::fixed_string<3> copy = tag;
const std::string source = "abc";
const fxstr::fixed_string<3> from_iterators(source.begin(), source.end());
```

通过别名模板可以从字面量推导长度，即 `fxstr::fixed_string s = "abc";`，这来自 P1814R0
（见「环境要求」）。逐字符的写法在 GCC 与 Clang 上同样可以推导，MSVC 需要显式给出长度。

### 容量

```cpp
static constexpr std::integral_constant<size_type, N> size;
static constexpr std::integral_constant<size_type, N> length;
static constexpr std::integral_constant<size_type, N> max_size;
static constexpr std::bool_constant<N == 0> empty;
```

它们是静态数据成员而不是函数，因此 `s.size()` 与 `decltype(s)::size` 都可用，且不需要
访问对象。`length` 的拼写与 `std::string_view` 一致。

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.size == 5);
static_assert(fxstr::fixed_string<0>::empty);
```

### 元素访问

```cpp
constexpr const_reference operator[](size_type pos) const;
constexpr const_reference at(size_type pos) const;   // freestanding 下被删除
constexpr const_reference front() const;
constexpr const_reference back() const;
```

- `operator[]` 不做检查，precondition 是 `pos < N`。
- `at` 在启用异常时抛出 `std::out_of_range`，禁用异常时调用 `std::abort()`，freestanding 构建中该函数被删除。
- `front` 与 `back` 要求字符串非空。

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(tag[1] == 'e');
static_assert(tag.front() == 'g');
static_assert(tag.back() == 't');
```

### 迭代器

```cpp
constexpr const_iterator begin() const noexcept;
constexpr const_iterator end() const noexcept;
constexpr const_iterator cbegin() const noexcept;
constexpr const_iterator cend() const noexcept;
constexpr const_reverse_iterator rbegin() const noexcept;
constexpr const_reverse_iterator rend() const noexcept;
constexpr const_reverse_iterator crbegin() const noexcept;
constexpr const_reverse_iterator crend() const noexcept;
```

连续且不可变：`&*begin() == data()`，`end() - begin() == N`。

```cpp
constexpr fxstr::fixed_string<3> tag = "get";
static_assert(*tag.begin() == 'g');
for (char c : tag) {
    // g、e、t
}
```

### 数据与视图

```cpp
constexpr const_pointer data() const noexcept;
constexpr const_pointer c_str() const noexcept;
constexpr std::basic_string_view<CharT> view() const noexcept;
constexpr operator std::basic_string_view<CharT>() const noexcept;
```

数组始终带结尾：`data()[N] == '\0'`，`c_str()` 依赖这一点。隐式转换让 `fixed_string`
可以直接传给接受 `string_view` 的接口。

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.view() == "fxstr");
std::string_view borrowed = name;
```

### 子串

```cpp
template <size_type Pos = 0, size_type Count = N - Pos>
constexpr basic_fixed_string<CharT, Count> substr() const noexcept;
```

两个参数都是模板参数，结果类型自带长度，运行期不保存长度。`Pos <= N` 与
`Pos + Count <= N` 在编译期检查。

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
constexpr auto verb = request.substr<0, 3>();   // fxstr::fixed_string<3>
constexpr auto path = request.substr<4>();      // fxstr::fixed_string<6>
static_assert(verb == "GET");
static_assert(path == "/index");
```

### 查找

```cpp
static constexpr size_type npos = static_cast<size_type>(-1);

constexpr bool starts_with(std::basic_string_view<CharT> prefix) const noexcept;
constexpr bool starts_with(CharT ch) const noexcept;
constexpr bool ends_with(std::basic_string_view<CharT> suffix) const noexcept;
constexpr bool ends_with(CharT ch) const noexcept;
constexpr bool contains(std::basic_string_view<CharT> needle) const noexcept;
constexpr bool contains(CharT ch) const noexcept;
constexpr size_type find(std::basic_string_view<CharT> needle, size_type pos = 0) const noexcept;
constexpr size_type find(CharT ch, size_type pos = 0) const noexcept;
constexpr size_type rfind(std::basic_string_view<CharT> needle, size_type pos = npos) const noexcept;
constexpr size_type rfind(CharT ch, size_type pos = npos) const noexcept;
constexpr int compare(std::basic_string_view<CharT> other) const noexcept;
```

每个函数都转发到同名的 `std::basic_string_view` 操作，因此 `npos` 的值与
`std::basic_string_view<CharT>::npos` 相同，结果也与标准库一致。

```cpp
constexpr fxstr::fixed_string<10> request = "GET /index";
static_assert(request.starts_with("GET"));
static_assert(request.ends_with("dex"));
static_assert(request.contains('/'));
static_assert(request.find('/') == 4);
static_assert(request.rfind('.') == fxstr::fixed_string<11>::npos);
```

### 拼接

```cpp
template <std::size_t N2>
constexpr basic_fixed_string<CharT, N + N2>
operator+(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept;

constexpr basic_fixed_string<CharT, N + 1>
operator+(const basic_fixed_string& lhs, CharT rhs) noexcept;

constexpr basic_fixed_string<CharT, 1 + N>
operator+(CharT lhs, const basic_fixed_string& rhs) noexcept;

template <std::size_t N2>
consteval basic_fixed_string<CharT, N + N2 - 1>
operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept;

template <std::size_t N1>
consteval basic_fixed_string<CharT, N1 + N - 1>
operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept;
```

结果长度在编译期算好。接收字面量的重载是 `consteval`，不能在运行期使用；运行期需要先
构造 `constexpr` 字符串。

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(verb + suffix == "GET /index");
static_assert(verb + " /index" == "GET /index");   // consteval 重载
static_assert('#' + verb == "#GET");
```

`fxstr::concat` 一次遍历拼出任意多个部分，开销随总字符数线性增长，而不是随链长平方增长。

```cpp
template <class... Parts>
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string 与单字符参数
template <class... Parts>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;   // 参数含字符数组时
```

- 参数可以是 `fixed_string`、字符数组（字符串字面量或数组变量）或单个字符，字符须属于受支持的
  字符类型（`char`、`wchar_t`、`char8_t`、`char16_t`、`char32_t`）；字符类型必须一致，且至少要有
  一个参数。其他标量类型、指针以及非字符类型的数组或 `fixed_string` 会被拒绝。
- 结果是 `basic_fixed_string<CharT, total>`（字符类型为 `char` 时即 `fixed_string`），长度是
  各部分长度之和，在编译期算好。接收字符数组的重载是 `consteval`，与 `operator+` 的字面量重载
  一致，并要求每个数组部分以 NUL 结尾。

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```

### 比较

```cpp
template <std::size_t N2>
constexpr bool operator==(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;

template <std::size_t N2>
constexpr auto operator<=>(const basic_fixed_string&, const basic_fixed_string<CharT, N2>&) noexcept;
```

与字面量的 `==`、`<=>` 重载是 `consteval`，只能用在常量表达式里；运行期通过 `view()`
比较。排序按字典序。

```cpp
constexpr fxstr::fixed_string<3> a = "abc";
constexpr fxstr::fixed_string<4> b = "abcd";
static_assert(a < b);
static_assert(a == "abc");
```

### 哈希、格式化与流输出

```cpp
template <class CharT, std::size_t N>
struct std::hash<fxstr::basic_fixed_string<CharT, N>>
    : std::hash<std::basic_string_view<CharT>> {};

template <class CharT, std::size_t N>
struct std::formatter<fxstr::basic_fixed_string<CharT, N>, CharT>
    : std::formatter<std::basic_string_view<CharT>, CharT> {};
```

`std::hash` 与 `std::string_view` 共用实现，相同内容的字符串哈希值相同，因此可以直接作为
无序容器的键。存在 `<format>` 时提供 `std::formatter`，支持宽度、对齐与填充字符。

```cpp
constexpr fxstr::fixed_string<5> name = "fxstr";
std::unordered_map<fxstr::fixed_string<5>, int> counts;   // 哈希与相等比较
std::cout << name << '\n';                                // operator<<
std::format("{:>8}", name);                               // "   fxstr"
```

### 交换

```cpp
constexpr void swap(basic_fixed_string& other) noexcept;

template <class CharT, std::size_t N>
constexpr void swap(basic_fixed_string<CharT, N>& lhs, basic_fixed_string<CharT, N>& rhs) noexcept;
```

原地交换字符，两个字符串的类型必须相同。

```cpp
constexpr fxstr::fixed_string<3> left_source = "abc";
constexpr fxstr::fixed_string<3> right_source = "xyz";
fxstr::fixed_string<3> left = left_source;
fxstr::fixed_string<3> right = right_source;
left.swap(right);   // left == "xyz"
```

## 配置

| 宏 | 默认值 | 作用 |
| -- | ------ | ---- |
| `FXSTR_ASSERT` | `assert` | runtime 下 precondition 不满足时调用。 |
| `FXSTR_NO_CHECKS` | 未定义 | 完全去掉检查，precondition 不满足就是 undefined behavior。 |

不要求异常支持：启用异常时 `at` 抛出 `std::out_of_range`，否则调用 `std::abort()`。
常量求值期间违反 precondition 是编译错误，运行期则终止进程。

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

`--cxxstd=c++23`（或 `c++26`）可以切换测试与示例使用的标准：

```bash
xmake f -y --cxxstd=c++23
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
| `test/construction_test.cpp` | 构造函数与 deduction guide |
| `test/access_test.cpp` | 容量、元素访问、迭代器、子串 |
| `test/search_test.cpp` | `starts_with`、`ends_with`、`contains`、`find`、`rfind`、`compare` |
| `test/search_differential_test.cpp` | 用随机输入把查找函数与 `std::string_view` 逐项对比 |
| `test/interop_test.cpp` | 拼接、比较、`swap`、哈希、格式化 |
| `test/spec_test.cpp` | P3094R6 要求的成员类型、容量成员与函数签名 |

`test/negative/` 是一个小型 CMake 工程：其中每个片段都是必须编译失败的误用，只要有一个
片段被接受，配置阶段就会失败。`ci/freestanding-check.cpp` 用 `-ffreestanding` 编译，目的相同。

## 与 P3094R6 的差异

| 特性 | fxstr | P3094R6 |
| ---- | ----- | ------- |
| `substr<Pos, Count>` | 提供 | 不提供 |
| 查找函数 | 提供 | 不提供 |
| `concat(...)` | 提供 | 不提供 |
| `npos` | 提供 | 不提供 |
| 非成员 `swap`（ADL） | 提供 | 不提供 |
| `char8_t`、`char16_t`、`char32_t` 的流输出 | 专门的 `static_assert` 诊断 | 不提供 |
| 以 `std::array` 为源时的编译期尺寸检查 | 提供 | 不提供 |
| contract 检查（`FXSTR_ASSERT`、`FXSTR_NO_CHECKS`） | 提供，可配置 | 只规定 undefined behavior |

字面量构造、比较和拼接在两者中都是 `consteval`，并且两者都要求别名模板 CTAD。

## 项目结构

```
include/fixed_string.hpp   库本身
test/                      GoogleTest 测试套件与负例编译测试
examples/                  单位符号、HTTP 请求行、运行期分发
ci/                        编译检查与 CMake 消费者
cmake/                     包配置与 pkg-config 模板
ports/fxstr/               vcpkg overlay port
```

## 许可证

MIT，见 [LICENSE](LICENSE)。
