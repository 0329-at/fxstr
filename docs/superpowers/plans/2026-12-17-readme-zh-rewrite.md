# README.zh-CN.md 重写 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把 `README.zh-CN.md` 重写成独立组织、上手与理解优先的中文文档，术语口径统一，且不改变任何技术事实与代码示例。

**Architecture:** 先落骨架与校验脚手架（一个临时 TU 锁住「示例必须仍可编译」），再分四步逐节填充（为什么/快速开始 → 典型场景/设计要点 → API 速查/常见坑 → 附录），最后做全量验证。全程只改一个文件。

**Tech Stack:** Markdown；g++（MinGW GCC 16.2）做代码片段语法检查；PowerShell 5.1 做术语 grep 与锚点核对。

## Global Constraints

- 只改 `README.zh-CN.md`，外加 `README.md` 的 Compile-time semantics 一节（仅修正事实错误的示例与说明，见 Task 3）；CHANGELOG、代码、构建配置、测试一律不动。
- 所有代码示例**逐字保留**，只允许把注释改成中文；新增示例必须同步进校验 TU。
- 与 P3094R6 的差异表、配置宏表、环境要求表的数值与内容不变。
- 不引入实现尚未支持的新断言。
- **术语保留英文**（四类）：生态/工具 `header-only`、`overlay port`、`freestanding`、`hosted`、`probe`、`formatter`；语言机制 `NTTP`、`structural type`、`trivially copyable`、`standard layout`、`deduction guide`、`alias template`、`partial specialization`、`concept`、`constraint`、`fold expression`、`instantiation`；迭代器/范围 `single-pass input iterator`、`sentinel`、`range`；缩写 `ADL`、`CTAD`、`UB`。
- **术语用中文**：编译期 / 运行期、常量表达式 / 常量求值、前置条件 / 契约、未定义行为、堆分配。
- 保留英文的词**首次出现给一次中文解释**（例如「`NTTP`（非类型模板参数）」），之后只写英文；用中文的词在全文只出现一种写法。
- 标识符、标准库符号、提案编号（P3094R6 / P1814R0 / P3861R1）、编译器与工具名（GCC / Clang / MSVC / xmake / CMake / vcpkg / pkg-config / GoogleTest）、关键字 `consteval`（首次解释为「立即函数」）始终保留英文。
- 速查表**自足，不链 `README.md`**；顶部保留语言切换与一句「本文按上手与理解组织，逐成员 API 参考见 `README.md`」。
- 安装示例照旧钉 `v1.0.1`，并加一行说明：`concat` 需要 1.1.0，标签发布前请用 `GIT_TAG main` 或本地路径。
- 不写实现细节（accessor、`concat_part` 机制）、本机环境限制（gtest 装不上）、过程文档。
- 校验环境：g++ 是 MinGW GCC 16.2；`python` 3.15；**没有可用的 bash**（`C:\Windows\system32\bash.exe` 是坏掉的 WSL 残桩）；shell 是 Windows PowerShell 5.1（无 `&&`/`||`，用单引号字面量，检查 `$LASTEXITCODE`）。
- 提交信息用英文，沿用现有风格（`docs:`），每个任务一次提交。

---

### Task 1: 骨架与校验脚手架

**Files:**

- Modify: `README.zh-CN.md`（整体替换为骨架）
- Create: `build-cmake/readme-snippets.cpp`（校验 TU，已被 `.gitignore` 忽略）
- Create: `build-cmake/readme-old.md`（旧文件副本，仅供后续任务引用）

**Interfaces:**

- Consumes: 当前 `README.zh-CN.md`（示例与事实的来源）。
- Produces:
  - `build-cmake/readme-snippets.cpp`：包含当前 README 全部**可编译示例**的单个 TU；后续每个任务改动后都重跑它。
  - `README.zh-CN.md` 的骨架：标题、徽章、语言切换、一句说明、目录、六个 `##` 空节与三个附录空节。**后续任务只填充对应小节，不改这些标题文字**（目录与标题必须保持一致）。

- [ ] **Step 1: 备份旧文件**

```powershell
Copy-Item README.zh-CN.md build-cmake/readme-old.md
Get-Item build-cmake/readme-old.md | Select-Object FullName, Length
```

Expected: 输出文件路径与长度（约 20 KB）。

- [ ] **Step 2: 写校验 TU**

以**当前 README 的示例块为准**逐块复制进 `build-cmake/readme-snippets.cpp`；标记为「错误示例」的块（编译期语义一节里那段运行期调用 `consteval` 的代码）**不要**放进 TU。若不同小节的示例出现同名变量（`verb`、`request` 等），只在 TU 内加后缀区分，**不改 README**。

TU 需要包含的头文件：`<cstdint>`、`<format>`、`<fixed_string.hpp>`、`<iostream>`、`<string>`、`<string_view>`、`<unordered_map>`。

骨架如下（按当前 README 的示例填全）：

```cpp
// 校验 TU：README.zh-CN.md 里所有可编译示例，逐字复制。
// README 中标注为「错误示例」的片段故意不放进来。
#include <cstdint>
#include <format>
#include <fixed_string.hpp>
#include <iostream>
#include <string>
#include <string_view>
#include <unordered_map>

// ---- 快速开始：编译期校验 IPv4 ----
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

// ---- 典型场景：单位符号 ----
template <fxstr::fixed_string Symbol, int Scale>
struct unit {
    static constexpr auto symbol = Symbol;
    static constexpr int scale = Scale;
};

using kilometre = unit<"km", 1000>;
static_assert(kilometre::symbol == "km");

// ---- 用法：拼接请求行 ----
constexpr fxstr::fixed_string method = "GET";
constexpr fxstr::fixed_string path = "/users/42";
constexpr auto request_line = method + ' ' + path;
static_assert(request_line == "GET /users/42");

// ---- 用法：运行期构造 ----
void runtime_construction(std::string_view input)
{
    fxstr::fixed_string<7> text(input.begin(), input.end());
    (void)text;
}

// ---- 用法：查找与子串 ----
constexpr fxstr::fixed_string url = "https://example.com/index.html";
static_assert(url.starts_with("https://"));
static_assert(url.ends_with(".html"));
static_assert(url.find("example") == 8);
static_assert(url.substr<8, 7>() == "example");

// ---- 用法：格式化 ----
void formatting()
{
    std::string line = std::format("{:>8}", fxstr::fixed_string{"fxstr"});
    (void)line;
}

// ---- 构造示例 ----
constexpr fxstr::fixed_string<3> tag{'g', 'e', 't'};
constexpr fxstr::fixed_string<3> copy = tag;
static_assert(copy == "get");

void from_iterators()
{
    const std::string source = "abc";
    const fxstr::fixed_string<3> value(source.begin(), source.end());
    (void)value;
}

// ---- 容量 ----
constexpr fxstr::fixed_string<5> name = "fxstr";
static_assert(name.size == 5);
static_assert(fxstr::fixed_string<0>::empty);

// ---- 元素访问 / 迭代器 / 数据与视图 ----
static_assert(tag[1] == 'e');
static_assert(tag.front() == 'g');
static_assert(tag.back() == 't');
static_assert(*tag.begin() == 'g');
static_assert(name.view() == "fxstr");

void view_conversion()
{
    std::string_view borrowed = name;
    (void)borrowed;
}

// ---- 子串 ----
constexpr fxstr::fixed_string<10> request = "GET /index";
constexpr auto verb = request.substr<0, 3>();
constexpr auto sub_path = request.substr<4>();
static_assert(verb == "GET");
static_assert(sub_path == "/index");

// ---- 查找 ----
static_assert(request.starts_with("GET"));
static_assert(request.ends_with("dex"));
static_assert(request.contains('/'));
static_assert(request.find('/') == 4);
static_assert(request.rfind('.') == fxstr::fixed_string<11>::npos);

// ---- 拼接 ----
constexpr fxstr::fixed_string<3> verb2 = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(verb2 + suffix == "GET /index");
static_assert(verb2 + " /index" == "GET /index");
static_assert('#' + verb2 == "#GET");

// ---- concat ----
static_assert(fxstr::concat(verb2, suffix) == "GET /index");
static_assert(fxstr::concat(verb2, " /index", '?') == "GET /index?");

// ---- 比较 ----
constexpr fxstr::fixed_string<3> a = "abc";
constexpr fxstr::fixed_string<4> b = "abcd";
static_assert(a < b);
static_assert(a == "abc");

// ---- 哈希、格式化与流输出 ----
void hash_format_stream()
{
    std::unordered_map<fxstr::fixed_string<5>, int> counts;
    counts[name] = 1;
    std::cout << name << '\n';
    std::string formatted = std::format("{:>8}", name);
    (void)formatted;
}

// ---- 交换 ----
void swapping()
{
    fxstr::fixed_string<3> left = "abc";
    fxstr::fixed_string<3> right = "xyz";
    left.swap(right);
}

int main() { return 0; }
```

- [ ] **Step 3: 跑基线编译（建立「示例当前可编译」的基线）**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
g++ -std=c++23 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++23 exit=$LASTEXITCODE"
```

Expected: 两行都是 `exit=0`。若失败，**修 TU 而不是改 README**（通常是重名变量或缺少 include），并在报告里说明改了什么。

- [ ] **Step 4: 把 README.zh-CN.md 替换为骨架**

```markdown
# fxstr

[![CI](https://github.com/0329-at/fxstr/actions/workflows/ci.yml/badge.svg)](https://github.com/0329-at/fxstr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/0329-at/fxstr)](https://github.com/0329-at/fxstr/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

[English](README.md) | **简体中文**

<!-- 一句话定位 + 本文说明，后续任务填充 -->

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

## 快速开始

## 典型场景

## 设计要点

## API 速查

## 常见坑

## 构建与测试

## 项目结构

## 许可证
```

- [ ] **Step 5: 重跑编译并确认改动范围**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
git diff --stat
```

Expected: `exit=0`；`git diff --stat` 只列出 `README.zh-CN.md`。

- [ ] **Step 6: 提交**

```bash
git add README.zh-CN.md
git commit -m "docs: reset the Chinese README to a skeleton for the rewrite"
```

---

### Task 2: 「为什么需要它」与「快速开始」

**Files:**

- Modify: `README.zh-CN.md`（填充顶部一句话定位与说明、`## 为什么需要它`、`## 快速开始`）

**Interfaces:**

- Consumes: Task 1 的骨架与 `build-cmake/readme-snippets.cpp`；`build-cmake/readme-old.md` 里的示例与事实。
- Produces: 顶部定位句与说明、「为什么需要它」「快速开始」两节正文；后续任务不再改动这两节与顶部。

- [ ] **Step 1: 写顶部定位与说明**

必须包含：

- 一句话定位：零依赖、`header-only` 的 C++20 库，提供 P3094R6 的 `fixed_string` 接口；容量是类型的一部分，因此字符串可以作为 `NTTP` 传入并在编译期校验。
- 说明句：本文按上手与理解组织，逐成员 API 参考见 `README.md`。

- [ ] **Step 2: 写「为什么需要它」**

必须包含（每条一两句，不要展开成教程）：

- C++20 的 `NTTP` 要求 `structural type`：`const char*` 不行（标准直接禁止指向字符串字面量的指针作 NTTP；字面量地址由实现决定、跨编译单元可能不一致是次要因素）；`std::array<char, N>` 每个长度一个类型，还要自己处理结尾的 `'\0'` 与比较；`std::string_view` 要等 C++26 的 P3861R1，且等价性按指针而非内容。
- 为什么不做成 view：16 字节比小字符串本身还大；拼接与子串的结果有悬垂风险；`NTTP` 等价性会按地址比较。
- 结论一句：长度进类型、内容按值比较、可当模板参数的字符串。

- [ ] **Step 3: 写「快速开始」**

必须包含：

- 安装六种方式（保留 `build-cmake/readme-old.md` 里的命令与代码块，注释中文化）：复制头文件、xmake、CMake FetchContent、已安装包（`find_package`）、vcpkg `overlay port`、pkg-config。
- FetchContent 示例照旧钉 `GIT_TAG v1.0.1`，并在其后加一行说明：`concat` 需要 1.1.0，标签发布前请用 `GIT_TAG main` 或本地路径。
- 第一个例子：编译期校验 IPv4（代码块逐字保留）。
- 一句话说明长度推导（`fxstr::fixed_string s = "abc";`，依赖 `alias template`（别名模板）的 CTAD（类模板实参推导，P1814R0））与编译器下限表（GCC 13.1 / Clang 19.1 / MSVC 19.27（VS 2019 16.7）/ Apple Clang 17.0（Xcode 16.3））。
- `std::format` 可选（标准库提供 `<format>` 时启用）与 MSVC 19.27（及目前所有已发布版本）逐字符形式无法推导长度这两条，一句话带过，细节留给「常见坑」。

- [ ] **Step 4: 校验**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
$prose = [regex]::Replace((Get-Content README.zh-CN.md -Raw), '(?s)```.*?```', '')
$prose | Select-String -Pattern 'compile-time|runtime|heap allocation|precondition|contract|undefined behavior'
```

Expected: `exit=0`；术语 grep 无输出（代码块已被剥离，所以只出现在示例里的 `"runtime"` 字符串不会误报）。

- [ ] **Step 5: 提交**

```bash
git add README.zh-CN.md
git commit -m "docs: write the motivation and quick start sections in Chinese"
```

---

### Task 3: 「典型场景」与「设计要点」

**Files:**

- Modify: `README.zh-CN.md`（填充 `## 典型场景`、`## 设计要点`）
- Modify: `README.md`（仅修正 Compile-time semantics 一节的错误示例与说明）

**Interfaces:**

- Consumes: Task 1 的骨架与校验 TU、`build-cmake/readme-old.md` 中的示例与三张表（差异表、配置宏表、环境要求表）。
- Produces: 「典型场景」「设计要点」两节正文；三张表以**原样内容**出现在文中。

- [ ] **Step 1: 写「典型场景」**

三个场景，代码块逐字保留（注释中文化）：

- 单位符号：`template <fxstr::fixed_string Symbol, int Scale> struct unit`，`using kilometre = unit<"km", 1000>;`。
- HTTP 请求行编译期解析：用 `find` / `substr<Pos, Count>()` 把协议格式的约束从运行期挪到编译期；说明依赖模板里调用成员模板要写 `.template substr<...>()`。示例必须像 `examples/02_http_request.cpp` 那样用三元表达式把偏移挡住，否则 `npos` 会先触发 `substr` 的 `static_assert`，守卫形同虚设。
- 运行期命令分派：`std::unordered_map<fxstr::fixed_string<4>, route>` 作键（`std::hash` 与 `std::string_view` 一致），以及用流迭代器做运行期构造。

- [ ] **Step 2: 写「设计要点」**

必须包含以下小节（用 `###` 标题）：

1. **类型模型与硬约束**（用表格）：`data_` 公开且是唯一数据成员、`sizeof == N + 1`、trivially copyable、standard layout、除 `fixed_string<0>` 外没有默认构造函数、不可变、值语义、删除 `operator new` 与 `operator new[]`（保留 `::new` 定位构造：类作用域的删除声明会遮蔽未加 `::` 的写法；标准容器与 `std::construct_at` 可正常存储，不能堆分配）。
2. **编译期语义与 `consteval` 边界**（按核实后的规则写，**不要**沿用旧 README 的错误示例）：`consteval` 调用要求实参是常量表达式。用字面量构造运行期对象是允许的（`fxstr::fixed_string<3> a{"abc"};` 与 `b("abc")` 都能编译）；真正编译失败的是用**运行期对象**去拼字面量或比字面量（`runtime_value + "de"`、`runtime_value == "abc"` 报 `call to consteval function ... is not a constant expression`）。运行期可用的写法：迭代器对构造、先有 `constexpr` 常量再拷贝、通过 `view()` 比较。
3. **单遍构造与 `concat`**（1.1.0 新增）：链式 `operator+` 每一步都把已有全部字符拷进新值，总拷贝量随链长平方增长；`concat` 一次遍历拼出结果，随总字符数线性增长。给出 `concat` 两个重载的签名与参数规则（`fixed_string` / 字符数组 / 单字符；同一字符类型；至少一个参数；非字符类型被拒；含字符数组时是 `consteval` 且要求每个数组部分以 NUL 结尾）。**不写** accessor、`concat_part` 等实现细节。
4. **契约检查**：`FXSTR_ASSERT`（默认 `assert`）、`FXSTR_NO_CHECKS`（完全去掉检查，违反前置条件即未定义行为）；常量求值期间违反前置条件是编译错误，运行期终止进程；`at()` 启用异常时抛 `std::out_of_range`，否则 `std::abort()`。
5. **freestanding**：`-ffreestanding` + C++23 下不包含 `<ostream>` / `<stdexcept>`，`at()` 被删除，不声明 `operator<<` 与 `std::formatter`。
6. **与 P3094R6 的差异**：原样保留差异表（`substr<Pos, Count>`、查找函数、`concat(...)`、`npos`、非成员 `swap`（ADL）、三种宽字符的流输出诊断、`std::array` 源的编译期尺寸检查、契约检查）。

- [ ] **Step 2b: 修正 `README.md` 的 Compile-time semantics 一节**

把该节的三行示例换成核实过的版本，并把「A `fixed_string` therefore cannot be built from a literal at runtime」改成准确表述：

```cpp
fxstr::fixed_string<3> a{"abc"};   // ok: the literal makes the consteval call a constant expression

void f(fxstr::fixed_string<3> runtime_value)
{
    auto bad = runtime_value + "de";         // error: consteval call is not a constant expression
    bool bad2 = runtime_value == "abc";      // error: same
    bool ok = runtime_value.view() == "abc"; // ok: compare through view()
}
```

说明文字改成：literal 构造、接收字面量的拼接与比较都是 `consteval`，因此它们要求实参是常量表达式；用运行期对象拼字面量或比字面量会编译失败。

- [ ] **Step 3: 校验**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
$prose = [regex]::Replace((Get-Content README.zh-CN.md -Raw), '(?s)```.*?```', '')
$prose | Select-String -Pattern 'compile-time|runtime|heap allocation|precondition|contract|undefined behavior'
"--- 表格行数 ---"
(Select-String -Path README.zh-CN.md -Pattern '^\| ' | Measure-Object).Count
```

Expected: `exit=0`；术语 grep 无输出；三张表（差异表、配置宏表、环境要求表）与 `build-cmake/readme-old.md` 逐行比对一致，另加新写的硬约束表。

- [ ] **Step 4: 提交**

```bash
git add README.zh-CN.md
git commit -m "docs: write the scenario and design sections in Chinese"
```

---

### Task 4: 「API 速查」与「常见坑」

**Files:**

- Modify: `README.zh-CN.md`（填充 `## API 速查`、`## 常见坑`）

**Interfaces:**

- Consumes: Task 1 的骨架与校验 TU；`build-cmake/readme-old.md` 中各 API 小节的签名（作为速查表「关键签名」的来源）。
- Produces: 「API 速查」（11 组，自足、不链 `README.md`）与「常见坑」（6 条）。

- [ ] **Step 1: 写「API 速查」**

按用途分 11 组，每组给**用途一句话 + 该组的签名清单 + 该组原有的可运行示例**（示例逐字保留自旧 README，只允许把注释改成中文；签名清单可以列全该组成员，但不逐成员展开说明文字），**不链 `README.md`**：

1. 构造：逐字符包、`consteval` 字面量、迭代器对、`std::from_range`（C++23）；长度可由字面量推导（`alias template` 的类模板实参推导）。
2. 容量：`size` / `length` / `max_size` / `empty` 是静态数据成员（`std::integral_constant` / `std::bool_constant`），既可当值也可当调用。
3. 元素访问：`operator[]`（前置条件 `pos < N`）、`at()`、`front()`、`back()`。
4. 迭代器：`begin/end/cbegin/cend/rbegin/rend/crbegin/crend`，连续且不可变。
5. 数据与视图：`data()`、`c_str()`、`view()`、到 `std::basic_string_view` 的隐式转换；`data()[N] == '\0'` 恒成立。
6. 子串：`substr<Pos, Count>()`，两个参数都是模板参数，越界在编译期检查。
7. 查找：`starts_with` / `ends_with` / `contains` / `find` / `rfind` / `compare` / `npos`，全部转发到 `std::basic_string_view`。
8. 拼接：`operator+` 五个重载 + `concat` 两个重载；结果长度在编译期算好；接收字面量的重载是 `consteval`。
9. 比较：`operator==` / `operator<=>`；与字面量的重载是 `consteval`；排序按字典序。
10. 哈希、格式化与流输出：`std::hash`（与 `std::string_view` 共用实现）、`std::formatter`（`hosted` 且标准库提供 `<format>` 时）、`operator<<`。
11. 交换：成员 `swap` 与非成员 `swap`（ADL）。

陷阱就地标注：字面量相关重载是 `consteval`；`at()` 在 freestanding 下被删除；`operator[]` 不抛异常，违反前置条件由契约检查处理（默认终止，`FXSTR_NO_CHECKS` 下为未定义行为）。

- [ ] **Step 2: 写「常见坑」**

六条，每条一句话加一行示例或说明：

1. `consteval` 调用要求实参是常量表达式：用字面量构造运行期对象没问题，但用**运行期对象**拼字面量或比字面量会编译失败——改用 `view()` 比较，或先有 `constexpr` 常量再拷贝。
2. MSVC 19.27 及目前所有已发布版本的逐字符形式（`fixed_string{'a', 'b'}`）都无法推导长度，只能显式给出；GCC 与 Clang 对字面量与逐字符两种写法都能推导。
3. 不同长度是不同类型——转换用 `substr<Pos, Count>()` 或迭代器对构造。
4. `FXSTR_NO_CHECKS` 下违反前置条件是未定义行为。
5. `concat` 要求所有参数同一字符类型，且拒绝标量、指针，以及非字符类型的数组或 `fixed_string`。
6. freestanding 下 `at()` 被删除。

- [ ] **Step 3: 校验**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
$prose = [regex]::Replace((Get-Content README.zh-CN.md -Raw), '(?s)```.*?```', '')
$prose | Select-String -Pattern 'compile-time|runtime|heap allocation|precondition|contract|undefined behavior'
"--- 误译检查 ---"
$prose | Select-String -Pattern '非类型模板参数|结构化类型|平凡可复制|标准布局|推导指引|别名模板|偏特化|折叠表达式|单趟输入迭代器|哨兵|参数依赖查找|类模板实参推导'
```

Expected: `exit=0`；第一条 grep 无输出；第二条只允许命中「保留英文的词首次出现的中文解释」（例如 `NTTP`（非类型模板参数）），其余命中都是误译，需要改成英文。

- [ ] **Step 4: 提交**

```bash
git add README.zh-CN.md
git commit -m "docs: add the API quick reference and pitfalls sections in Chinese"
```

---

### Task 5: 附录（构建与测试、项目结构、许可证）

**Files:**

- Modify: `README.zh-CN.md`（填充 `## 构建与测试`、`## 项目结构`、`## 许可证`）

**Interfaces:**

- Consumes: Task 1 的骨架；`build-cmake/readme-old.md` 的构建与测试内容。
- Produces: 三个附录小节；至此全文六段主体与附录齐备。

- [ ] **Step 1: 写「构建与测试」**

保留旧文件里的命令与测试文件表（注释中文化）：

- xmake：`xmake f -y` / `xmake build fxstr_test example_01_unit_symbols example_02_http_request example_03_runtime_dispatch` / `xmake run example_02_http_request` / `xmake test`；`--cxxstd=c++23`（或 `c++26`）切换标准。
- CMake 构建示例：`cmake -S . -B build -DFXSTR_BUILD_EXAMPLES=ON` / `cmake --build build` / 运行示例。
- 测试文件表：`construction_test.cpp`、`access_test.cpp`、`search_test.cpp`、`search_differential_test.cpp`、`interop_test.cpp`、`spec_test.cpp`、以及 1.1.0 新增的 `concat_test.cpp`（覆盖 `concat` 与 `operator+` 链的一致性）。
- 负向编译测试：`test/negative/` 里每个片段都必须编译失败，有一个被接受则配置阶段失败；`ci/freestanding-check.cpp` 用 `-ffreestanding` 编译。
- **不要**写本机环境限制（例如 gtest 在某台机器上装不上）。

- [ ] **Step 2: 写「项目结构」与「许可证」**

项目结构按仓库当前实际内容列出（比旧文件多两项）：

```text
include/fixed_string.hpp   库本身
test/                      GoogleTest 测试套件与负例编译测试
examples/                  单位符号、HTTP 请求行、运行期分发
bench/                     编译期开销基准：probe（探针）、measure.py 与结果文件
ci/                        编译检查与 CMake 消费者
cmake/                     包配置与 pkg-config 模板
ports/fxstr/               vcpkg overlay port
docs/                      设计文档与实施计划
```

许可证：MIT，见 `LICENSE`。

- [ ] **Step 3: 校验**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
$prose = [regex]::Replace((Get-Content README.zh-CN.md -Raw), '(?s)```.*?```', '')
$prose | Select-String -Pattern 'compile-time|runtime|heap allocation|precondition|contract|undefined behavior'
```

Expected: `exit=0`；术语 grep 无输出。

- [ ] **Step 4: 提交**

```bash
git add README.zh-CN.md
git commit -m "docs: write the build, layout and license sections in Chinese"
```

---

### Task 6: 全量验证与收尾

**Files:**

- Modify: `README.zh-CN.md`（只修正验证中发现的问题）

**Interfaces:**

- Consumes: 前五个任务产出的完整文档与 `build-cmake/readme-snippets.cpp`。
- Produces: 通过全部四项验证的 `README.zh-CN.md`。

- [ ] **Step 1: 代码片段编译（C++20 与 C++23）**

```powershell
g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++20 exit=$LASTEXITCODE"
g++ -std=c++23 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only build-cmake/readme-snippets.cpp
"c++23 exit=$LASTEXITCODE"
```

Expected: 两行都是 `exit=0`。若失败，说明重写过程中某个示例被改动了——把示例改回与旧文件逐字一致（注释除外）。

- [ ] **Step 2: 术语双向核对**

```powershell
$prose = [regex]::Replace((Get-Content README.zh-CN.md -Raw), '(?s)```.*?```', '')
"--- 不应出现的英文（中文化词被写回英文） ---"
$prose | Select-String -Pattern 'compile-time|runtime|heap allocation|precondition|contract|undefined behavior'
"--- 误译（该保留英文的词被翻译） ---"
$prose | Select-String -Pattern '非类型模板参数|结构化类型|平凡可复制|标准布局|推导指引|别名模板|偏特化|折叠表达式|单趟输入迭代器|哨兵|参数依赖查找|类模板实参推导'
"--- 该保留英文的词确实出现 ---"
$prose | Select-String -Pattern 'NTTP|structural type|trivially copyable|standard layout|deduction guide|alias template|partial specialization|concept|constraint|fold expression|instantiation|single-pass input iterator|sentinel|range|ADL|CTAD|UB|header-only|overlay port|freestanding|hosted|probe|formatter' | Measure-Object | ForEach-Object { "命中 $($_.Count) 行" }
```

Expected: 第一段无输出；第二段只允许命中「保留英文的词首次出现的中文解释」；第三段有命中。`概念` / `约束` / `范围` / `实例化` 在中文里也是普通词，只有指代语言机制时才必须用英文——命中时逐条看语境判断。

- [ ] **Step 3: 目录与标题一致**

```powershell
"--- 标题 ---"
Select-String -Path README.zh-CN.md -Pattern '^## ' | ForEach-Object { $_.Line }
"--- 目录条目 ---"
Select-String -Path README.zh-CN.md -Pattern '^- \[' | ForEach-Object { $_.Line }
```

Expected: 目录条目与 `## ` 标题一一对应（9 条对 9 个），锚点由标题文字决定，逐条比对。

- [ ] **Step 4: 改动范围**

```powershell
git log --oneline -8
```

从上面找到本计划第一个提交（Task 1）的父提交，然后：

```powershell
git diff --name-only <Task1 的父提交>..HEAD
git status --short
```

Expected: `git diff --name-only` 只列出 `README.zh-CN.md` 与 `README.md`；工作树干净（`build-cmake/` 被 `.gitignore` 忽略，不会出现）。

- [ ] **Step 5: 通读一遍并提交（若 Step 1–4 发现问题已修正）**

通读全文，确认：没有实现细节（accessor、`concat_part`）、没有本机环境限制、没有过程文档；「安装」章节的钉版说明仍在；速查表里没有指向 `README.md` 的链接。

```bash
git add README.zh-CN.md
git commit -m "docs: finalize the rewritten Chinese README"
```

Expected: 若 Step 1–4 未发现任何问题，本步无改动可提交——在报告里说明「无需提交」。

- [ ] **Step 6: 本地跑一次 GoogleTest 套件（用户要求）**

```powershell
xmake f -y -m release --toolchain=mingw
xmake build -y fxstr_test
xmake run fxstr_test
```

Expected: 测试全部通过。这是对库本身的回归确认——文档改动不应影响它。若失败且原因与文档改动无关（例如依赖安装失败），**如实记录在报告里，不要顺手改代码或构建配置**。

---

## 完成标准

1. `README.zh-CN.md` 六段主体 + 三个附录齐备，目录与标题一一对应。
2. 校验 TU 在 C++20 与 C++23 下 `-fsyntax-only` 均通过（示例逐字保留）。
3. 术语双向核对通过：用中文的词没有被写成英文，该保留英文的词没有被翻译。
4. 全文没有实现细节、本机环境限制、过程文档；速查表不链 `README.md`；安装示例钉 `v1.0.1` 并带 1.1.0 说明。
5. `git diff --stat` 显示全程只改过 `README.zh-CN.md` 与 `README.md` 的 Compile-time semantics 一节。
6. 重写完成后本地跑一次 GoogleTest 套件并记录结果（见 Task 6 Step 6）。
