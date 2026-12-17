# fxstr 编译期构造路径性能优化 · 设计文档

- 日期：2026-12-17
- 范围：只重写内部实现 + 新增一个公开 API `fxstr::concat`；不放松任何零开销保证
- 状态：设计已确认，待写实施计划

## 1. 背景与实测基线

### 1.1 测量环境

MinGW GCC 16.2（`x86_64-posix-seh`）、`-std=c++20`、`-fsyntax-only`、3 次取最小；Windows PowerShell 5.1；CMake 4.5.0-rc3。
本机无 `cl`、无 `clang++`、无 `pwsh`，有 Python 3.15.2。

### 1.2 基线数据

| 指标 | 数值 |
| --- | --- |
| 头文件预处理展开行数 | 57,612 |
| 空 TU | 42 ms |
| 核心集合（string_view/compare/concepts/type_traits/iterator/array/cassert/cstdlib/cstddef） | 576 ms |
| 仅包含头文件、不实例化 | 1046 ms |
| `<format>` 单独 | 918 ms / 47,270 行 |
| `<ranges>` 单独 | 642 ms |
| `<ostream>` 单独 | 603 ms |
| `<algorithm>` 单独 | 313 ms |
| `<array>` 单独 | 164 ms |
| `operator+` 链 1 / 4 / 16 / 64 / 256 层 | 1070 / 1096 / 1146 / 1398 / **3116** ms |
| `operator+` 链 1024 层 | 编译失败（`-ftemplate-depth=900`） |
| `substr<1>` 链 1 / 16 / 48 层 | 1078 / 1110 / 1177 ms |
| constexpr 峰值 ops（`-fconstexpr-ops-limit` 二分） | 底噪 8565；`operator+` 链 256 层 30,618 |
| 运行期 `.text`（`-O2`，7 个包装函数） | 616 B |

### 1.3 结论

1. **链式拼接是唯一被证实的编译期热点**：`operator+` 链从 64 层到 256 层，编译时间增量从 +328 ms 涨到 +2046 ms，呈超线性增长。原因是每一步都把已有全部字符拷进新值，总拷贝量 O(N²/2)——这是值语义加长度进类型的固有代价。
2. **运行期 codegen 已接近最优**，无改动空间（`fixed_string<8>` 的 `a == b` 编译为单条 8 字节字比较；`find` 为 `memchr` 加内联循环；`hash` 调 `_Hash_bytes` 且必须与 `string_view` 保持一致）。
3. **包含成本是全库最大的单项开销**（约 470 ms/TU，占固定成本 45%），但不在本次范围内（见第 8 节）。

### 1.4 测量方法更正（重要）

早期一轮结论「constexpr 几乎不要钱」是**错误**的，已撤回：

- `-fconstexpr-ops-limit` 是**单次常量求值**的预算，不是累计量；其 8565 的底噪来自 `<format>` 拉入的 `<charconv>` 查表（`__from_chars_alnum_to_val_table`），会掩盖库自身的求值成本。**累计 constexpr 成本必须用编译时间随链长的增长来衡量**，ops-limit 只作辅助指标。
- 探针阶段曾因在 PowerShell 函数里对自动变量 `$args` 做 splat，导致命令未真正执行，产出一批「11 ms」的假数据。harness 必须内置失败对照组（见 4.3）。

## 2. 目标与验收阈值

硬约束（全部不变）：`sizeof == N + 1`、trivially copyable、standard layout、structural type、零依赖、P3094R6 接口、无默认构造（`spec_test` 有断言）。

| 探针 | 基线 | 目标 |
| --- | --- | --- |
| p0 仅包含头文件 | 1046 ms | 不得回退 |
| p1 `operator+` 链 256 层 | 2987 ms | **≤ 2200 ms** |
| p2 `concat` 256 段（与 p1 最终内容相同：256 个单字符） | 新增，无基线 | **≤ 1300 ms**（接近 p0） |
| p3 `substr` 链 48 层 | 1177 ms | 不得回退 |
| p4 运行期 `.text` | 632 B | 不得高于基线 |
| p5 空 TU | 42 ms | 记录噪声 |

说明：内部重写只能削掉常数因子（每步从「2 遍拷贝 + 逐字符检查」降到「1 遍」），**消不掉二次方**；真正消除二次方靠新增的 `fxstr::concat`。阈值与基线已在 2026-12-17 用 `bench/measure.py` 在同一工作目录下重新冻结（见 `bench/results/baseline-gcc16-mingw.md`）；`p4` 的 `.text` 会随工作目录路径变化，只能在同一路径下比较。

## 3. 设计

### 3.1 内部单遍构造路径

现状（`operator+` 与 `substr`）：零初始化临时数组 → 拷贝 → 再用迭代器对构造拷第二遍，且第二遍带逐字符 `detail::expects` 分支。

改为私有 tag 构造器，直接写入 `data_`：

```cpp
namespace detail {
struct fixed_string_access;
struct concat_tag {};
}

template <typename CharT, std::size_t N>
class basic_fixed_string {
    friend struct detail::fixed_string_access;

    template <class... Parts>
    constexpr explicit basic_fixed_string(detail::concat_tag, const Parts&... parts) noexcept;
};
```

- 一次遍历写入 `data_`，无临时数组、无逐字符检查（各段长度都是编译期常量）。
- 私有构造路径提供两种形式：
  1. 变参 parts（供 `concat` 与 `operator+` 使用）；
  2. 「指针 + 编译期长度」（供 `substr` 使用，从 `data_ + Pos` 拷 `Count` 个字符）。
- `substr` 原有的两条 `static_assert`（`Pos <= N`、`Pos + Count <= N`）保持不变，负向测试 `FXSTR_SUBSTR_PAST_END` 仍然有效。
- 用 `friend struct detail::fixed_string_access` 而不是给变参函数模板写 friend 声明：后者在 MSVC 上最易出问题，且会改变公开接口面。
- `data_` 保持公开（structural type 前提）与默认成员初始化 `= {}`；零填充那一次多余写入**先保留**，等 harness 显示值得时再单独评估去掉。
- 现有五个 `operator+` 重载与 `substr` 改为调用这条路径；签名、`consteval`、`noexcept` 全部不变，字面量拼接仍为 `consteval`。

### 3.2 公开 API：`fxstr::concat`

```cpp
namespace fxstr {

// 全部参数为 fixed_string / 单字符（无字面量）：运行期可用
template <class... Parts>
    requires (sizeof...(Parts) > 0) && detail::concat_parts_ok<Parts...>
              && (!detail::concat_has_literal<Parts...>)
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept;

// 至少一个参数是字符串字面量：consteval，与 P3094 字面量拼接语义一致
template <class... Parts>
    requires (sizeof...(Parts) > 0) && detail::concat_parts_ok<Parts...>
              && detail::concat_has_literal<Parts...>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept;

}
```

- 返回 `basic_fixed_string<CharT, (part_length<Parts> + ...)>`。
- `part_length`：`basic_fixed_string<CharT, N>` → N；`CharT[M]` → M − 1（并校验末元素为 `CharT{}`）；`CharT` → 1。
- 含数组参数的重载是 `consteval`，末元素校验失败即为编译错误（与现有字面量重载一致）。
- 只接受这三种参数；`string_view`、迭代器、范围**不支持**——它们的长度不在类型里，无法在编译期求和。
- 字符类型必须全一致，混用直接拒绝；空包不允许（`CharT` 无法推导）。
- 两个重载的约束严格互斥，由 `detail::concat_has_literal<Parts...>` 保证。
- 链式 `a + b + c` 仍走 `operator+`（保持 P3094 语义）；`concat(a, b, c)` 走单次遍历。

### 3.3 不改动的部分

比较（`==`/`<=>`）、查找（`starts_with`/`ends_with`/`contains`/`find`/`rfind`/`compare`）、`std::hash`、`std::formatter`、流输出、`at()`、freestanding 守卫——实现全部保持原样。

## 4. 基准 harness

### 4.1 目录（全部提交，含 `results/`）

```
bench/
  probes/
    p0_header_only.cpp     只包含头文件，不实例化任何模板
    p1_plus_chain.cpp      -DCHAIN_N=n：operator+ 链
    p2_concat_parts.cpp    -DPARTS_N=n：同样内容用 fxstr::concat 一次拼出（线性对照）
    p3_substr_chain.cpp    -DSUB_N=n：substr<1> 链
    p4_codegen.cpp         ==/</find/starts_with/hash/operator[] 的运行期包装，产出 .o
    p5_empty.cpp           空 TU，噪声基线
  measure.py               跑全部探针，输出 markdown 表格
  results/                 结果文件（前后对比依据）
```

### 4.2 指标与跨编译器映射

| 指标 | GCC / Clang | MSVC |
| --- | --- | --- |
| 编译时间（3 次取最小） | `-fsyntax-only` | `/Zs` |
| 预处理展开行数 | `-E` | `/E` |
| constexpr 峰值 ops（二分） | `-fconstexpr-ops-limit` / `-fconstexpr-steps` | `/constexpr:steps` |
| 峰值内存 | `-fmem-report` | `/d1reportMemory`（不可用则跳过） |
| `.text` 大小 | `size` | `dumpbin /headers`，不可用则记 `.obj` 大小 |

### 4.3 健壮性要求

- 先跑一个**必然失败**的对照（不存在的源文件）验证退出码检测有效，检测不到就整体中止。
- 全部参数用 argv 列表传递，不做 shell 字符串拼接。
- 计时取 N 次最小值（默认 3）。
- 结果文件头记录编译器版本、机器、日期、runs 次数。

### 4.4 CI

新增 `workflow_dispatch` 手动触发的 `bench` job：跑 `python bench/measure.py`，结果表作为 artifact 上传。**不做门禁**。

## 5. 验证

- 新增 `test/concat_test.cpp`：`concat` 结果与 `operator+` 链逐字节一致，覆盖空 `fixed_string<0>`、空字面量 `""`、单字符、含字面量（consteval 路径）、纯 `fixed_string`（运行期路径）、`fixed_wstring`。
- `test/negative/CMakeLists.txt` 补三条必须被拒绝的片段：`concat()` 空包、`concat` 混用 `char`/`wchar_t`、字面量末元素不是 ``'\0'`。
- 现有测试全绿：spec_test、construction、access、search、interop、search_differential、negative、freestanding、no-exceptions、C++23 job。
- 头文件顶部三条零开销 `static_assert` 原样保留。

## 6. 风险与对策

| 风险 | 对策 |
| --- | --- |
| 私有 tag 构造 + friend accessor 在 MSVC/Clang 的 constexpr 行为差异 | 靠现有四平台 CI 矩阵兜底，不过不合并 |
| `constexpr` / `consteval` 两个 `concat` 重载约束不互斥 | 用 trait 做 `requires`，测试各覆盖一条路径 |
| 去掉 `data_` 零填充可能影响其它构造路径的常量求值 | 本次保留零填充，仅在 harness 显示值得时单独评估 |
| 模板实例化深度 | `concat` 是变参，不随段数增长递归深度；`operator+` 链在 1024 层撞 `-ftemplate-depth=900`，`concat` 不会 |
| 性能回退 | p0/p3/p4 阈值为「不得回退」，harness 数字是合并依据 |

## 7. 文档与版本

- 版本 1.0.1 → 1.1.0，三处同步：`xmake.lua`、`CMakeLists.txt`、`ports/fxstr/vcpkg.json`（CI 有 version consistency 作业）。
- `README.md` 与 `README.zh-CN.md` 的 API 章节新增 `concat`。
- `CHANGELOG.md` 新增 `[1.1.0]`：Added `fxstr::concat`；Changed 拼接与 `substr` 改为单遍构造。

## 8. 明确不做

- **包含瘦身**：`<format>`/`<ranges>`/`<algorithm>`/`<ostream>`/`<array>` 贡献的约 470 ms/TU 固定成本保持不变。这是全库最大的单项开销，harness 的 p0 会持续记录，但本次不碰。
- 比较、查找、hash 的实现不动。
- 不做运行期纳秒基准。
- 除新增 `fxstr::concat` 外不改公开接口。
- `docs/zhihu-fxstr.md`（未跟踪草稿）不在范围内。

## 9. 实施顺序

1. harness 落地并冻结基线（p0–p5）。
2. 内部单遍构造路径（`operator+` / `substr`）→ 现有测试全绿 + p1 达标。
3. `fxstr::concat` 双重重载 → 新增测试与负向片段 + p2 达标。
4. 文档、版本号、CHANGELOG。
5. CI `bench` job（`workflow_dispatch`）。
