# README.zh-CN.md 重写 · 设计文档

- 日期：2026-12-17
- 范围：**只重写 `README.zh-CN.md`**；`README.md`、CHANGELOG、代码、构建配置一律不动
- 状态：设计已确认，待写实施计划

## 1. 背景与问题

现行中文 README 是逐句镜像英文版写成的，读起来像机翻：

- **术语中英混用且不统一**：同一概念一会儿 `compile-time` 一会儿「编译期」，一会儿 `precondition` 一会儿「前置条件」，一会儿 `contract` 一会儿「契约」。
- **有通行中文术语却直接用英文**：`heap allocation`、`single-pass input iterator`、`probe`、`undefined behavior`、`deduction guide` 等。
- **英文语序的直译**：「数组始终带结尾」「且不需要访问对象」「连续且不可变」「类型不可变：长度固定，字节内容是字符加一个结尾的 `'\0'`」。

参考对象：drogon 的中文 README 保留标识符与专有名词（epoll、HTTP、ORM、AOP），其余用自然中文，不逐句对齐英文版。

## 2. 决定

| 项目 | 决定 |
| --- | --- |
| 组织方式 | 中文版**独立组织**，不再逐句镜像英文版 |
| 定位 | **上手与理解优先**；速查表自足，逐成员完整签名以英文版为权威（顶部一句指路，不逐组链接） |
| 范围 | 只重写 `README.zh-CN.md` |
| 骨架 | 六段主体（为什么需要它 / 快速开始 / 典型场景 / 设计要点 / API 速查 / 常见坑）+ 末尾附录（构建与测试、项目结构、许可证），见第 3 节 |
| 术语 | 见第 4 节 |
| 安装示例钉版 | 照旧钉 `v1.0.1` 并加一行说明（见第 5 节） |

## 3. 骨架与内容分配

1. **为什么需要它**（新增）
   - C++20 的 NTTP 要求 structural type：`const char*` 不行（字面量地址由实现决定，跨编译单元可能不一致）、`std::array<char, N>` 每个长度一个类型且要自己处理结尾 `'\0'` 与比较、`std::string_view` 要等 C++26 的 P3861R1 且等价性按指针而非内容。
   - 为什么不做成 view：16 字节比小字符串本身还大；拼接与子串结果有悬垂风险；NTTP 等价性会按地址比较。
2. **快速开始**
   - 安装（复制头文件 / xmake / CMake FetchContent / 已安装包 / vcpkg overlay port / pkg-config）。
   - 第一个例子：编译期校验 IPv4。
   - 一句话说明 `fxstr::fixed_string s = "abc";` 的长度推导与编译器下限。
3. **典型场景**
   - 单位符号、HTTP 请求行编译期解析、运行期命令分派（`unordered_map<fixed_string<4>, route>` 与流迭代器构造）。
4. **设计要点**（中文版独有）
   - 类型模型与硬约束表：`data_` 公开、`sizeof == N + 1`、trivially copyable、standard layout、无默认构造、不可变、值语义、删除 `operator new`。
   - 编译期语义与 `consteval` 边界，以及运行期怎么绕（迭代器对、先有 `constexpr` 常量再拷贝、`view()`）。
   - 1.1.0 的单遍构造与 `concat`：为什么链式 `operator+` 是二次方、`concat` 为何线性。
   - 契约检查：`FXSTR_ASSERT` / `FXSTR_NO_CHECKS`；常量求值中违反前置条件即编译错误。
   - freestanding 行为（`at()` 被删除、不声明 `operator<<` 与 `std::formatter`）。
   - 与 P3094R6 的差异表。
5. **API 速查**（按用途分组）
   - 构造 / 容量 / 元素访问 / 迭代器 / 数据与视图 / 子串 / 查找 / 拼接（`operator+` 五种 + `concat` 两种）/ 比较 / 哈希·格式化·流输出 / 交换。
   - 每组：用途一句话 + 关键签名；速查表自足，不链到 `README.md`。
   - 陷阱就地标注：字面量相关重载是 `consteval`、`at()` 在 freestanding 下被删除等。
6. **常见坑**
   - 运行期不能直接用字面量构造；MSVC 19.27 逐字符形式无法推导长度；不同长度是不同类型；`FXSTR_NO_CHECKS` 下违反前置条件是未定义行为；`concat` 要求同一字符类型且拒绝非字符类型；freestanding 下 `at()` 被删除。
7. **构建与测试**（简）、**项目结构**、**许可证**。

### 3.1 取舍

- **保留**：全部代码示例、与 P3094R6 的差异表、配置宏表、环境要求表。
- **弱化**：逐成员的完整签名块不搬进中文版；速查表自足，不逐组链到英文版。
- **新增**：为什么需要它、设计要点、常见坑。
- **不写**：实现细节（accessor、`concat_part` 机制）、本机环境问题（gtest 装不上）、过程文档。

篇幅预计与现在相当或略短：速查表比逐成员签名块紧凑，新增三节补回来。

## 4. 术语口径

**保留英文**（四类全部保留）：

- 生态/工具：`header-only`、`overlay port`、`freestanding`、`hosted`、`probe`、`formatter`
- 语言机制：`NTTP`、`structural type`、`trivially copyable`、`standard layout`、`deduction guide`、`alias template`、`partial specialization`、`concept`、`constraint`、`fold expression`、`instantiation`
- 迭代器/范围：`single-pass input iterator`、`sentinel`、`range`
- 缩写：`ADL`、`CTAD`、`UB`

**用中文**：

编译期 / 运行期、常量表达式 / 常量求值、前置条件 / 契约、未定义行为、堆分配。

**始终保留英文**：标识符（`data_`、`view()`、`substr<Pos, Count>()`、`FXSTR_*`）、标准库符号（`std::integral_constant`、`std::out_of_range`）、提案编号（P3094R6 / P1814R0 / P3861R1）、编译器与工具名（GCC / Clang / MSVC / xmake / CMake / vcpkg / pkg-config / GoogleTest）、关键字 `consteval`（首次出现解释为「立即函数」）。

规则：保留英文的词**首次出现给一次中文解释**（例如「`NTTP`（非类型模板参数）」），之后只写英文；用中文的词在全文只出现一种写法。

## 5. 与英文版的关系、安装钉版

- 中文版是独立文档：顶部保留语言切换，并加一句「本文按上手与理解组织，逐成员 API 参考见 `README.md`」。
- **速查表自足，不逐组链到 `README.md`**；读者需要完整签名时自行前往英文版（顶部那句说明已指路）。
- `README.md` 与所有代码不动。
- **安装钉版**：FetchContent 示例照旧钉 `v1.0.1`（现存标签），并加一行说明「`concat` 需要 1.1.0，标签发布前请用 `GIT_TAG main` 或本地路径」。既不指向不存在的标签，也不让读者以为装到的版本有 `concat`。v1.1.0 标签打出后再把两处一起改掉（不在本次范围）。

## 6. 不改动的技术事实

- 所有代码示例逐字保留，只允许把注释改成中文。
- 差异表、配置宏表、环境要求表的数值与内容不变。
- 不引入实现尚未支持的新断言。

## 7. 验证方式

1. 把 README 里所有**可编译**的代码片段抽成一个临时 TU（放 gitignore 的 `build-cmake/`），`g++ -std=c++20` 与 `-std=c++23` 各做一次 `-fsyntax-only`；标注为「错误示例」的片段不入 TU。
2. 术语一致性：grep 确认用中文的词没有被写成英文（`compile-time`、`runtime`、`heap allocation`、`precondition`、`contract`、`undefined behavior` 不应出现），并确认该保留英文的词（`NTTP`、`sentinel`、`ADL` 等）没有被翻译；保留英文的词只在首次出现处带中文解释。
3. 链接：只核对中文版内部锚点（目录条目与章节标题一致）；速查表不再链英文版。
4. `git diff --stat` 只应出现 `README.zh-CN.md`。

## 8. 明确不做

- 不改 `README.md`、CHANGELOG、代码、构建配置、测试。
- 不新增 `bench/README.md`（本次范围外）。
- 不改安装示例的钉版目标（等 v1.1.0 标签）。
- 不在 README 里写实现细节、本机环境限制或过程文档。

## 9. 实施顺序

1. 写「为什么需要它」与「快速开始」。
2. 写「典型场景」与「设计要点」。
3. 写「API 速查」与「常见坑」。
4. 写「构建与测试 / 项目结构 / 许可证」，补语言切换与顶部说明。
5. 跑第 7 节的四项验证，提交。
