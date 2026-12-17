# fxstr 编译期构造路径性能优化 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把 `operator+` 与 `substr()` 改成单遍原地构造，并新增 `fxstr::concat(...)` 变参拼接，使链式拼接的编译期成本从二次方降到线性。

**Architecture:** 在 `basic_fixed_string` 内新增私有的 `detail::concat_tag` 构造路径（变参 parts 形式与「指针 + 长度」形式），由现有 `operator+`/`substr()` 与新的 `fxstr::concat` 共用；`fxstr::concat` 通过 `friend struct detail::fixed_string_access` 访问私有构造器，公开接口面不变。先落地 `bench/` 基准 harness 并冻结基线，之后每个任务用同一脚本对比前后数字。

**Tech Stack:** C++20 header-only 库；本机 MinGW GCC 16.2；CMake 4.5 + Ninja 跑负向编译测试；Python 3.15 跑基准；GitHub Actions 跑 gtest 与四平台矩阵。

## Global Constraints

- 硬约束不可放松：`sizeof(fixed_string<N>) == N + 1`、`std::is_trivially_copyable_v`、`std::is_standard_layout_v`、structural type（`data_` 必须保持 public）、零依赖、P3094R6 接口。
- **不得新增默认构造函数**：`test/spec_test.cpp` 有 `static_assert(!std::is_default_constructible_v<text>)`。
- 现有五个 `operator+` 重载与 `substr()` 的签名、`consteval`、`noexcept`、`[[nodiscard]]` 全部保持不变。
- 头文件顶部三条 `static_assert` 原样保留；`data_` 的默认成员初始化 `= {}` 保留。
- 不做包含瘦身：`<format>`/`<ranges>`/`<algorithm>`/`<ostream>`/`<array>` 一律不动。
- 不动比较、查找、`std::hash`、`std::formatter`、流输出、`at()`。
- **本机验证限制（已实测）**：`xmake f -y -m release --toolchain=gcc` 会失败（gtest 1.17.0 安装需要 Visual Studio，报 `vs not found!`）。因此本地只用纯编译检查与负向编译测试，gtest 套件由 CI 运行。
- 本机可用命令（已实测通过）：
  - 编译检查：`g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`
  - 负向测试：`cmake -S test/negative -B build-cmake/negative-ninja -G Ninja -DCMAKE_MAKE_PROGRAM=F:/ninja-win/ninja.exe -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=20`（约 18 秒；该目录必须是全新目录，否则会因生成器缓存冲突报错）
  - 基准：`python bench/measure.py --label <label>`
- 本机无 PyYAML，`.github/workflows/ci.yml` 的改动只做文本核对，不做 YAML 解析。
- 提交信息用英文，沿用现有风格（`feat:`/`fix:`/`docs:`/`test:`/`chore:`），每个任务一次提交。

---

### Task 1: 基准 harness 与冻结基线

**Files:**

- Create: `bench/probes/p0_header_only.cpp`
- Create: `bench/probes/p1_plus_chain.cpp`
- Create: `bench/probes/p3_substr_chain.cpp`
- Create: `bench/probes/p4_codegen.cpp`
- Create: `bench/probes/p5_empty.cpp`
- Create: `bench/measure.py`
- Create: `bench/results/baseline-gcc16-mingw.md`（由脚本生成）

**Interfaces:**

- Consumes: 当前的 `include/fixed_string.hpp`。
- Produces: `python bench/measure.py --label <label>`，写出 `bench/results/<label>.md`，表格第一列是探针 id：`p0_header_only`、`p1_plus_chain_16`、`p1_plus_chain_64`、`p1_plus_chain_256`、`p3_substr_chain_48`、`p5_empty`、`p4_codegen`。后续任务只认这些 id，脚本的列名与 id 不得改动。

- [ ] **Step 1: 写五个探针**

`bench/probes/p0_header_only.cpp`

```cpp
// p0: the fixed cost of including the header, with nothing instantiated.
#include <fixed_string.hpp>

int main() { return 0; }
```

`bench/probes/p1_plus_chain.cpp`

```cpp
// p1: a chain of operator+ concatenations, one character per step.
// -DCHAIN_N=<n> selects the chain length.
#include <fixed_string.hpp>

#ifndef CHAIN_N
#define CHAIN_N 32
#endif

template <int I>
struct chain {
    static constexpr auto value = chain<I - 1>::value + fxstr::fixed_string{"x"};
};

template <>
struct chain<0> {
    static constexpr fxstr::fixed_string<0> value = "";
};

static_assert(chain<CHAIN_N>::value.size() == CHAIN_N);

int main() { return static_cast<int>(chain<CHAIN_N>::value.size() % 2); }
```

`bench/probes/p3_substr_chain.cpp`

```cpp
// p3: a chain of substr<1>() calls, one character dropped per step.
// -DSUB_N=<n> selects the number of steps.
#include <fixed_string.hpp>

#ifndef SUB_N
#define SUB_N 16
#endif

template <fxstr::fixed_string S, int I>
struct shrink {
    static constexpr auto value = shrink<S, I - 1>::value.template substr<1>();
};

template <fxstr::fixed_string S>
struct shrink<S, 0> {
    static constexpr auto value = S;
};

constexpr fxstr::fixed_string<64> big =
    "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ12";

static_assert(shrink<big, SUB_N>::value.size() == 64 - SUB_N);

int main() { return static_cast<int>(shrink<big, SUB_N>::value.size() % 2); }
```

`bench/probes/p4_codegen.cpp`

```cpp
// p4: non-constexpr wrappers around the runtime paths, compiled to an object file so
// that the generated code can be measured and disassembled.
#include <fixed_string.hpp>

#include <cstddef>
#include <functional>
#include <string_view>

using fs8 = fxstr::fixed_string<8>;

bool eq(const fs8& a, const fs8& b) { return a == b; }
bool lt(const fs8& a, const fs8& b) { return a < b; }
std::size_t find_ch(const fs8& a) { return a.find('x'); }
std::size_t find_str(const fs8& a, const fs8& b) { return a.find(b); }
bool sw(const fs8& a, std::string_view p) { return a.starts_with(p); }
std::size_t hash_of(const fs8& a) { return std::hash<fs8>{}(a); }
bool chk(const fs8& a, std::size_t i) { return a[i] == 'q'; }
```

`bench/probes/p5_empty.cpp`

```cpp
// p5: an empty translation unit, to measure the noise floor of the toolchain.
int main() { return 0; }
```

- [ ] **Step 2: 写 `bench/measure.py`**

```python
#!/usr/bin/env python3
"""fxstr benchmark harness.

Measures the compile-time cost of the header and of its constexpr construction paths,
the peak constexpr operation count and the size of the generated code.

Probes (see bench/probes/):
    p0_header_only   fixed cost of including the header
    p1_plus_chain    operator+ chain, -DCHAIN_N=<n>
    p2_concat_parts  fxstr::concat over n parts, -DPARTS_N=<n>   (registered in Task 3)
    p3_substr_chain  substr<1> chain, -DSUB_N=<n>
    p4_codegen       runtime wrappers, compiled to an object file
    p5_empty         empty translation unit (noise floor)

Usage:
    python bench/measure.py --label baseline
    python bench/measure.py --label after --cxx clang++ --runs 5
"""

from __future__ import annotations

import argparse
import datetime as dt
import os
import platform
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INCLUDE = ROOT / "include"
PROBES = ROOT / "bench" / "probes"
RESULTS = ROOT / "bench" / "results"

SYNTAX_PROBES = [
    ("p0_header_only", "p0_header_only.cpp", []),
    ("p1_plus_chain_16", "p1_plus_chain.cpp", [("CHAIN_N", "16")]),
    ("p1_plus_chain_64", "p1_plus_chain.cpp", [("CHAIN_N", "64")]),
    ("p1_plus_chain_256", "p1_plus_chain.cpp", [("CHAIN_N", "256")]),
    ("p3_substr_chain_48", "p3_substr_chain.cpp", [("SUB_N", "48")]),
    ("p5_empty", "p5_empty.cpp", []),
]

OPS_PROBES = [
    ("p1_plus_chain_256", "p1_plus_chain.cpp", [("CHAIN_N", "256")]),
    ("p3_substr_chain_48", "p3_substr_chain.cpp", [("SUB_N", "48")]),
]

# Memory is only measurable where the compiler reports it: GCC prints an allocation
# table with -fmem-report. Clang and MSVC report n/a.
MEM_PROBES = [
    ("p0_header_only", "p0_header_only.cpp", []),
    ("p1_plus_chain_256", "p1_plus_chain.cpp", [("CHAIN_N", "256")]),
    ("p3_substr_chain_48", "p3_substr_chain.cpp", [("SUB_N", "48")]),
]

OBJECT_PROBES = [("p4_codegen", "p4_codegen.cpp", [])]

OPS_LIMIT_HI = 500_000_000
OPS_BISECT_STEPS = 22


def detect_kind(cxx: str) -> str:
    if Path(cxx).stem.lower() == "cl":
        return "msvc"
    try:
        proc = subprocess.run([cxx, "--version"], capture_output=True,
                              encoding="utf-8", errors="replace", timeout=60)
    except OSError as exc:
        raise SystemExit(f"cannot run {cxx!r}: {exc}")
    text = (proc.stdout + proc.stderr).lower()
    if "microsoft" in text:
        return "msvc"
    if "clang" in text:
        return "clang"
    return "gcc"


def std_flag(kind: str) -> str:
    return "/std:c++20" if kind == "msvc" else "-std=c++20"


def include_flag(kind: str) -> str:
    return f"/I{INCLUDE}" if kind == "msvc" else f"-I{INCLUDE}"


def define_flag(kind: str, name: str, value: str) -> str:
    return f"/D{name}={value}" if kind == "msvc" else f"-D{name}={value}"


def syntax_flag(kind: str) -> str:
    return "/Zs" if kind == "msvc" else "-fsyntax-only"


def preprocess_flag(kind: str) -> str:
    return "/EP" if kind == "msvc" else "-E"


def ops_flag(kind: str, limit: int) -> str:
    if kind == "msvc":
        return f"/constexpr:steps={limit}"
    if kind == "clang":
        return f"-fconstexpr-steps={limit}"
    return f"-fconstexpr-ops-limit={limit}"


def run(args: list[str], timeout: int = 900) -> tuple[int, str, float]:
    start = time.perf_counter()
    proc = subprocess.run(args, capture_output=True, encoding="utf-8",
                          errors="replace", timeout=timeout, cwd=ROOT)
    return proc.returncode, proc.stdout + proc.stderr, time.perf_counter() - start


def base_args(cxx: str, kind: str) -> list[str]:
    return [cxx, std_flag(kind), include_flag(kind)]


def define_args(kind: str, defines: list[tuple[str, str]]) -> list[str]:
    return [define_flag(kind, name, value) for name, value in defines]


def control_check(cxx: str, kind: str) -> None:
    """A missing source file must fail. If it does not, exit codes are not observable
    and every measurement below would be meaningless."""
    args = base_args(cxx, kind) + [syntax_flag(kind), str(PROBES / "does-not-exist.cpp")]
    code, _, _ = run(args)
    if code == 0:
        raise SystemExit(
            "control check failed: a missing source file compiled successfully. "
            "Exit codes are not being detected, so no measurement can be trusted."
        )


def best_compile_ms(cxx: str, kind: str, source: Path,
                    defines: list[tuple[str, str]], runs: int) -> float:
    args = (base_args(cxx, kind) + [syntax_flag(kind)]
            + define_args(kind, defines) + [str(source)])
    best = None
    for _ in range(runs):
        code, out, elapsed = run(args)
        if code != 0:
            raise SystemExit(f"{source.name} failed to compile:\n{out[:4000]}")
        best = elapsed if best is None else min(best, elapsed)
    return best * 1000.0


def expanded_lines(cxx: str, kind: str, source: Path,
                   defines: list[tuple[str, str]]) -> int:
    args = (base_args(cxx, kind) + [preprocess_flag(kind)]
            + define_args(kind, defines) + [str(source)])
    code, out, _ = run(args)
    if code != 0:
        raise SystemExit(f"preprocessing {source.name} failed:\n{out[:4000]}")
    return out.count("\n") + 1


def peak_ops(cxx: str, kind: str, source: Path,
             defines: list[tuple[str, str]]) -> int | None:
    def compiles(limit: int) -> bool:
        args = (base_args(cxx, kind) + [syntax_flag(kind), ops_flag(kind, limit)]
                + define_args(kind, defines) + [str(source)])
        code, _, _ = run(args)
        return code == 0

    if not compiles(OPS_LIMIT_HI):
        return None
    lo, hi = 100, OPS_LIMIT_HI
    for _ in range(OPS_BISECT_STEPS):
        mid = (lo + hi) // 2
        if compiles(mid):
            hi = mid
        else:
            lo = mid
    return hi


def parse_size_kb(text: str) -> int | None:
    """Parse a GCC -fmem-report size such as 137M or 1684k into kilobytes."""
    units = {"k": 1, "M": 1024, "G": 1024 * 1024}
    if not text:
        return None
    suffix = text[-1]
    try:
        if suffix in units:
            return int(float(text[:-1]) * units[suffix])
        return int(float(text) // 1024)
    except ValueError:
        return None


def gcc_alloc_kb(cxx: str, source: Path,
                 defines: list[tuple[str, str]]) -> int | None:
    """Memory GCC still has allocated at the end of a syntax-only compile.

    This is the one figure -fmem-report prints in a stable, parseable form; it is
    not the process peak RSS.
    """
    args = ([cxx, "-std=c++20", f"-I{INCLUDE}", "-fsyntax-only", "-fmem-report"]
            + [f"-D{name}={value}" for name, value in defines] + [str(source)])
    code, out, _ = run(args)
    if code != 0:
        return None
    lines = out.splitlines()
    for index, line in enumerate(lines):
        if "Memory still allocated at the end of the compilation process" in line:
            for follow in lines[index + 1:index + 6]:
                fields = follow.split()
                if fields and fields[0] == "Total" and len(fields) >= 2:
                    return parse_size_kb(fields[1])
    return None


def object_sizes(cxx: str, kind: str, source: Path,
                 out_dir: Path) -> tuple[int, int | None]:
    out_dir.mkdir(parents=True, exist_ok=True)
    if kind == "msvc":
        obj = out_dir / f"{source.stem}.obj"
        args = base_args(cxx, kind) + ["/O2", "/c", str(source), f"/Fo{obj}"]
    else:
        obj = out_dir / f"{source.stem}.o"
        args = base_args(cxx, kind) + ["-O2", "-c", str(source), "-o", str(obj)]
    code, out, _ = run(args)
    if code != 0:
        raise SystemExit(f"compiling {source.name} to an object failed:\n{out[:4000]}")
    file_size = obj.stat().st_size
    size_tool = shutil.which("size")
    if size_tool is None:
        return file_size, None
    proc = subprocess.run([size_tool, str(obj)], capture_output=True,
                          encoding="utf-8", errors="replace")
    if proc.returncode != 0:
        return file_size, None
    rows = [line for line in proc.stdout.splitlines() if line.strip()]
    if len(rows) < 2:
        return file_size, None
    try:
        return file_size, int(rows[-1].split()[0])
    except (ValueError, IndexError):
        return file_size, None


def compiler_version(cxx: str, kind: str) -> str:
    if kind == "msvc":
        return "(msvc, version not queried)"
    code, out, _ = run([cxx, "--version"])
    if code != 0 or not out.strip():
        return f"(version query failed, exit {code})"
    return out.strip().splitlines()[0]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    parser.add_argument("--label", default="run")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--out-dir", default=str(ROOT / "build-cmake" / "bench-objects"))
    args = parser.parse_args()

    cxx = args.cxx
    kind = detect_kind(cxx)
    control_check(cxx, kind)

    rows = []
    for probe_id, filename, defines in SYNTAX_PROBES:
        source = PROBES / filename
        rows.append({
            "id": probe_id,
            "compile_ms": best_compile_ms(cxx, kind, source, defines, args.runs),
            "lines": expanded_lines(cxx, kind, source, defines),
        })

    ops = {probe_id: peak_ops(cxx, kind, PROBES / filename, defines)
           for probe_id, filename, defines in OPS_PROBES}

    objects = {probe_id: object_sizes(cxx, kind, PROBES / filename, Path(args.out_dir))
               for probe_id, filename, defines in OBJECT_PROBES}

    mem = {probe_id: (gcc_alloc_kb(cxx, PROBES / filename, defines) if kind == "gcc" else None)
           for probe_id, filename, defines in MEM_PROBES}

    lines = [
        f"# fxstr bench: {args.label}",
        "",
        f"- date: {dt.datetime.now().isoformat(timespec='seconds')}",
        f"- compiler: {cxx} ({kind}) - {compiler_version(cxx, kind)}",
        f"- platform: {platform.platform()}",
        f"- runs: {args.runs} (minimum reported)",
        "",
        "| probe | compile ms | expanded lines | peak constexpr ops | .text bytes | object bytes | gcc alloc KB |",
        "| --- | --- | --- | --- | --- | --- | --- |",
    ]
    known = {row["id"] for row in rows}
    for row in rows:
        peak = ops.get(row["id"])
        text, obj = objects.get(row["id"], (None, None))
        alloc = mem.get(row["id"])
        lines.append(
            f"| {row['id']} | {row['compile_ms']:.0f} | {row['lines']} | "
            f"{peak if peak is not None else 'n/a'} | "
            f"{text if text is not None else 'n/a'} | {obj if obj is not None else 'n/a'} | "
            f"{alloc if alloc is not None else 'n/a'} |"
        )
    for probe_id, (obj_size, text_size) in objects.items():
        if probe_id not in known:
            lines.append(
                f"| {probe_id} | n/a | n/a | n/a | "
                f"{text_size if text_size is not None else 'n/a'} | {obj_size} | n/a |"
            )

    report = "\n".join(lines) + "\n"
    RESULTS.mkdir(parents=True, exist_ok=True)
    out_path = RESULTS / f"{args.label}.md"
    out_path.write_text(report, encoding="utf-8")
    print(report)
    print(f"written to {out_path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
```

- [ ] **Step 3: 运行并核对数字**

Run: `python bench/measure.py --label baseline-gcc16-mingw`

Expected:
- 脚本不报 `control check failed`（如果报了，说明退出码检测失效，**不要**继续，先修脚本）。
- `p0_header_only` 约 1000–1100 ms；`p1_plus_chain_256` 约 2950–3200 ms；`p3_substr_chain_48` 约 1150–1200 ms；`p5_empty` 约 40–60 ms；`p4_codegen` 的 `.text bytes` 约 632（该值随工作目录路径变化，只能在同一路径下比较）。
- `p1_plus_chain_256` 的 peak constexpr ops 约 30000，其余 ops 约 8565。
- `gcc alloc KB` 列在 GCC 上有值（十万 KB 量级），在 clang / msvc 上是 `n/a`。
- 若某个数字与上述基线相差超过 20%，先查机器负载与编译器版本，确认原因后再继续；不要提交一份对不上的基线。

- [ ] **Step 4: 提交**

```bash
git add bench/probes bench/measure.py bench/results/baseline-gcc16-mingw.md
git commit -m "bench: add the compile-time measurement harness and freeze the baseline"
```

---

### Task 2: 单遍原地构造（`operator+` / `substr()`）

**Files:**

- Modify: `include/fixed_string.hpp`
  - `namespace detail` 段（类之前）：新增 `concat_tag`、`fixed_string_access` 前置声明、`concat_part` 主模板、`concat_part_like` 概念
  - 类内末尾新增 `private:` 段（私有构造器 + `append_part`）
  - 五个 `operator+` 重载与 `substr()` 改为调用私有构造路径
  - 类定义之后、deduction guides 之前：新增三个 `concat_part` 特化
- Test: `ci/header-check.cpp`（现有编译检查）、`test/negative/`（现有负向测试）

**Interfaces:**

- Consumes: `detail::expects`（现有）、`detail::concat_tag`（本任务新增）。
- Produces（Task 3 依赖，签名不得改动）：
  - `detail::concat_part<T>`，三个特化，各提供 `using char_type`、`static constexpr std::size_t length`、`static constexpr const char_type* data(const T&) noexcept`
  - `detail::concat_part_like<T>` 概念
  - `constexpr explicit basic_fixed_string(detail::concat_tag, const Parts&...) noexcept`（受 `detail::concat_part_like` 约束）
  - `constexpr explicit basic_fixed_string(detail::concat_tag, const CharT* first, std::size_t count) noexcept`

- [ ] **Step 1: 确认改动前是绿的**

Run: `g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`

Expected: 无输出，退出码 0。

Run: `cmake -S test/negative -B build-cmake/negative-ninja -G Ninja -DCMAKE_MAKE_PROGRAM=F:/ninja-win/ninja.exe -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=20`

Expected: 6 条 `rejected as expected`（C++20 配置；第 7 条 `FXSTR_FROM_RANGE_ARRAY_MISMATCH` 在 C++23 门后），`Configuring done`，退出码 0。

- [ ] **Step 2: 在 `namespace detail` 里加前置声明（类的定义之前）**

在现有 `static_range_size` 特化之后追加：

```cpp
// Tag for the single-pass construction path shared by operator+, substr() and
// fxstr::concat(): every part is copied straight into data_, with no temporary buffer
// and no per-character contract check (the lengths are compile-time constants).
struct concat_tag {};

// Grants fxstr::concat access to the private single-pass constructors.
struct fixed_string_access;

// Describes one operand of the single-pass construction: its character type, its
// length and where its characters are. Only the three supported operand kinds are
// specialized (after the class); anything else is rejected by concat_part_like.
template <typename T>
struct concat_part;

template <typename T>
concept concat_part_like = requires { typename concat_part<T>::char_type; };
```

- [ ] **Step 3: 在类定义之后加三个 `concat_part` 特化**

放在类的右花括号之后、`// ---------- Deduction guides ----------` 之前：

```cpp
namespace detail {

template <typename CharT, std::size_t N>
struct concat_part<basic_fixed_string<CharT, N>> {
    using char_type = CharT;
    static constexpr std::size_t length = N;
    static constexpr const CharT* data(const basic_fixed_string<CharT, N>& part) noexcept {
        return part.data();
    }
};

template <typename CharT, std::size_t M>
struct concat_part<CharT[M]> {
    using char_type = CharT;
    static constexpr std::size_t length = M - 1;
    static constexpr const CharT* data(const CharT (&part)[M]) noexcept { return part; }
};

template <typename CharT>
struct concat_part<CharT> {
    using char_type = CharT;
    static constexpr std::size_t length = 1;
    static constexpr const CharT* data(const CharT& part) noexcept { return &part; }
};

}  // namespace detail
```

- [ ] **Step 4: 在类内末尾加 `private:` 段**

放在流输出重载（`#if __STDC_HOSTED__` 块）之后、类的右花括号之前：

```cpp
private:
    friend struct detail::fixed_string_access;

    // Single-pass construction over a pack of parts. The caller guarantees that the
    // part lengths add up to N; the static_assert keeps that honest.
    template <typename... Parts>
        requires(detail::concat_part_like<Parts> && ...)
    constexpr explicit basic_fixed_string(detail::concat_tag, const Parts&... parts) noexcept
        : data_{} {
        static_assert((detail::concat_part<Parts>::length + ... + 0) == N,
                      "fxstr: the parts do not add up to the length of the fixed_string");
        CharT* out = data_;
        (append_part(out, parts), ...);
        *out = CharT{};
    }

    // The same path for a contiguous source of known length, used by substr().
    constexpr explicit basic_fixed_string(detail::concat_tag, const CharT* first,
                                          std::size_t count) noexcept
        : data_{} {
        for (std::size_t i = 0; i < count; ++i) {
            data_[i] = first[i];
        }
        data_[count] = CharT{};
    }

    template <typename Part>
    constexpr void append_part(CharT*& out, const Part& part) noexcept {
        using trait = detail::concat_part<Part>;
        const CharT* first = trait::data(part);
        for (std::size_t i = 0; i < trait::length; ++i) {
            *out++ = first[i];
        }
    }
```

`append_part` 必须是非 `const` 成员：它通过 `CharT*` 写入 `data_`。

- [ ] **Step 5: 改写五个 `operator+` 重载与 `substr()`**

把每个函数体换成一次私有构造调用，签名与 `consteval`/`noexcept`/`FXSTR_NODISCARD` 全部保持原样：

```cpp
template <std::size_t N2>
FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
constexpr friend basic_fixed_string<CharT, N + N2>
operator+(const basic_fixed_string& lhs, const basic_fixed_string<CharT, N2>& rhs) noexcept {
    return basic_fixed_string<CharT, N + N2>(detail::concat_tag{}, lhs, rhs);
}

FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
constexpr friend basic_fixed_string<CharT, N + 1> operator+(const basic_fixed_string& lhs,
                                                            CharT rhs) noexcept {
    return basic_fixed_string<CharT, N + 1>(detail::concat_tag{}, lhs, rhs);
}

FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
constexpr friend basic_fixed_string<CharT, 1 + N>
operator+(CharT lhs, const basic_fixed_string& rhs) noexcept {
    return basic_fixed_string<CharT, 1 + N>(detail::concat_tag{}, lhs, rhs);
}

// fixed_string + literal: the literal's extent determines the result size.
template <std::size_t N2>
FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
consteval friend basic_fixed_string<CharT, N + N2 - 1>
operator+(const basic_fixed_string& lhs, const CharT (&rhs)[N2]) noexcept {
    detail::expects(rhs[N2 - 1] == CharT{});
    return basic_fixed_string<CharT, N + N2 - 1>(detail::concat_tag{}, lhs, rhs);
}

// literal + fixed_string
template <std::size_t N1>
FXSTR_NODISCARD("concatenation returns a new string; ignoring the result is pointless")
consteval friend basic_fixed_string<CharT, N1 + N - 1>
operator+(const CharT (&lhs)[N1], const basic_fixed_string& rhs) noexcept {
    detail::expects(lhs[N1 - 1] == CharT{});
    return basic_fixed_string<CharT, N1 + N - 1>(detail::concat_tag{}, lhs, rhs);
}
```

`substr()` 只换函数体，保留两条 `static_assert`：

```cpp
template <size_type Pos = 0, size_type Count = N - Pos>
FXSTR_NODISCARD("substr returns a new string; ignoring the result is pointless")
constexpr basic_fixed_string<CharT, Count> substr() const noexcept {
    static_assert(Pos <= N, "substr offset is past the end of the string");
    static_assert(Pos + Count <= N, "substr range extends past the end of the string");
    return basic_fixed_string<CharT, Count>(detail::concat_tag{}, data_ + Pos, Count);
}
```

- [ ] **Step 6: 重跑编译检查与负向测试**

Run: `g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`

Expected: 无输出，退出码 0。若报 `no matching function for call to basic_fixed_string(detail::concat_tag, ...)`，说明 Step 3 的特化没被看到——确认它们在类定义之后、且在任何使用之前。

Run: `cmake -S test/negative -B build-cmake/negative-ninja -G Ninja -DCMAKE_MAKE_PROGRAM=F:/ninja-win/ninja.exe -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=20`

Expected: 6 条 `rejected as expected`（C++20），退出码 0。**特别确认** `FXSTR_SUBSTR_PAST_END` 与 `FXSTR_LITERAL_LENGTH` 仍然被拒。

- [ ] **Step 7: 跑基准并对照阈值**

Run: `python bench/measure.py --label after-single-pass`

Expected:
- `p1_plus_chain_256` **≤ 2200 ms**（基线 2987 ms）。
- `p0_header_only` 不高于基线 5%；`p3_substr_chain_48` 不高于基线 5%。
- `p4_codegen` 的 `.text bytes` 不得高于基线 632（同一工作目录下测量）。
- 若 `p1_plus_chain_256` 没有明显下降，检查是否真的走了私有构造路径（临时数组与 `std::ranges::copy` 应当已从这五个函数里消失）。

- [ ] **Step 8: 提交**

```bash
git add include/fixed_string.hpp bench/results/after-single-pass.md
git commit -m "perf: build operator+ and substr() results in a single pass"
```

---

### Task 3: `fxstr::concat` 变参拼接

**Files:**

- Modify: `include/fixed_string.hpp`（在 `concat_part` 特化之后新增 `first_part_char`、`concat_parts_ok`、`concat_has_literal`、`check_terminator`、`fixed_string_access` 定义与两个 `concat` 重载）
- Create: `bench/probes/p2_concat_parts.cpp`
- Modify: `bench/measure.py`（注册 p2 探针）
- Create: `test/concat_test.cpp`
- Modify: `test/negative/CMakeLists.txt`（新增三条负向片段）
- Modify: `ci/header-check.cpp`（新增 `concat` 的 `static_assert` 覆盖）

**Interfaces:**

- Consumes: Task 2 的 `detail::concat_part`、`detail::concat_part_like`、`detail::concat_tag` 与两个私有构造器。
- Produces:
  - `detail::first_part_char<Parts...>::type`
  - `detail::concat_parts_ok<Parts...>` 概念
  - `detail::concat_has_literal<Parts...>` 变量模板
  - `detail::fixed_string_access::make<CharT, N>(const Parts&...) noexcept`
  - `fxstr::concat(const Parts&...) noexcept`，两个互斥重载（`constexpr` / 含字面量时 `consteval`），返回 `basic_fixed_string<CharT, (length + ...)>`

- [ ] **Step 1: 先写测试，确认它失败**

`ci/header-check.cpp` 末尾（`int main()` 之前）追加：

```cpp
static_assert(fxstr::concat(small, "de") == "abcde");
static_assert(fxstr::concat(small, small, small).size() == 9);
static_assert(fxstr::concat(small, '!').size() == 4);
```

Run: `g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`

Expected: **失败**，报 `'concat' is not a member of 'fxstr'`。

`test/concat_test.cpp`（gtest，本机无法编译，由 CI 运行）：

```cpp
// concat() must agree with the operator+ chain byte for byte, and the result must keep
// the zero-overhead guarantees of the class.
#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <string_view>
#include <type_traits>

namespace {

constexpr fxstr::fixed_string<3> abc = "abc";
constexpr fxstr::fixed_string<2> de = "de";
constexpr fxstr::fixed_string<0> nothing = "";

// Compile-time agreement with the operator+ chain.
static_assert(fxstr::concat(abc, de) == "abcde");
static_assert(fxstr::concat(abc, de).size() == 5);
static_assert(fxstr::concat(abc, de).data()[5] == '\0');
static_assert(fxstr::concat(abc, de) == abc + de);

// Empty parts contribute nothing.
static_assert(fxstr::concat(abc, nothing, de) == "abcde");
static_assert(fxstr::concat(nothing, nothing).size() == 0);

// Single characters and string literals.
static_assert(fxstr::concat(abc, '!', de) == "abc!de");
static_assert(fxstr::concat(abc, "-", de) == "abc-de");
static_assert(fxstr::concat("x", abc) == "xabc");
static_assert(fxstr::concat(abc, "") == "abc");

// Wide characters use the same interface.
constexpr fxstr::fixed_wstring<2> ab = L"ab";
static_assert(fxstr::concat(ab, L"c") == L"abc");

// The result keeps the zero-overhead guarantees.
static_assert(sizeof(fxstr::concat(abc, de)) == 6);
static_assert(std::is_trivially_copyable_v<decltype(fxstr::concat(abc, de))>);

TEST(Concat, RuntimeOperandsUseTheConstexprOverload) {
    const fxstr::fixed_string<3> left = abc;
    const fxstr::fixed_string<2> right = de;
    const auto joined = fxstr::concat(left, right);
    EXPECT_EQ(joined.view(), "abcde");
    EXPECT_EQ(joined.data()[5], '\0');
}

TEST(Concat, AgreesWithTheOperatorChainAtRuntime) {
    const fxstr::fixed_string<3> left = abc;
    const fxstr::fixed_string<2> right = de;
    const auto chained = left + right;
    const auto joined = fxstr::concat(left, right);
    EXPECT_EQ(joined.view(), chained.view());
}

}  // namespace
```

- [ ] **Step 2: 写 traits、概念、accessor 与两个 `concat` 重载**

在 `include/fixed_string.hpp` 的 `concat_part` 特化之后（同一个 `namespace detail` 块内）追加：

```cpp
template <typename... Parts>
struct first_part_char;

template <typename First, typename... Rest>
struct first_part_char<First, Rest...> {
    using type = typename concat_part<First>::char_type;
};

// Every part must be supported and share one character type.
template <typename... Parts>
concept concat_parts_ok =
    (sizeof...(Parts) > 0) && (concat_part_like<Parts> && ...) &&
    (std::same_as<typename concat_part<Parts>::char_type,
                  typename first_part_char<Parts...>::type> && ...);

template <typename... Parts>
inline constexpr bool concat_has_literal = (std::is_array_v<Parts> || ...);

// A character array must end with the terminator; the consteval overload turns a
// violation into a compile error.
template <typename Part>
constexpr void check_terminator(const Part& part) {
    if constexpr (std::is_array_v<Part>) {
        expects(part[std::extent_v<Part> - 1] == typename concat_part<Part>::char_type{});
    }
}

struct fixed_string_access {
    template <typename CharT, std::size_t N, typename... Parts>
    static constexpr basic_fixed_string<CharT, N> make(const Parts&... parts) noexcept {
        return basic_fixed_string<CharT, N>(concat_tag{}, parts...);
    }
};
```

在 `namespace detail` 块之后（`fxstr` 命名空间内、`// ---------- Specialized algorithms ----------` 之前）追加：

```cpp
// ---------- Variadic concatenation: one pass over all parts ----------

// All parts are fixed_strings or single characters: usable at runtime.
template <typename... Parts>
    requires detail::concat_parts_ok<Parts...> && (!detail::concat_has_literal<Parts...>)
[[nodiscard]] constexpr auto concat(const Parts&... parts) noexcept {
    using char_type = typename detail::first_part_char<Parts...>::type;
    constexpr std::size_t total = (detail::concat_part<Parts>::length + ... + 0);
    return detail::fixed_string_access::make<char_type, total>(parts...);
}

// At least one part is a string literal: consteval, like the literal overloads of
// operator+. The terminator of every array part is checked while compiling.
template <typename... Parts>
    requires detail::concat_parts_ok<Parts...> && detail::concat_has_literal<Parts...>
[[nodiscard]] consteval auto concat(const Parts&... parts) noexcept {
    using char_type = typename detail::first_part_char<Parts...>::type;
    constexpr std::size_t total = (detail::concat_part<Parts>::length + ... + 0);
    (detail::check_terminator(parts), ...);
    return detail::fixed_string_access::make<char_type, total>(parts...);
}
```

- [ ] **Step 3: 重跑编译检查**

Run: `g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`

Expected: 无输出，退出码 0。

若报两个 `concat` 重载歧义，检查 `concat_has_literal` 是否同时出现在两个 `requires` 子句里且互为否定。

- [ ] **Step 4: 加三条负向片段并重跑负向测试**

在 `test/negative/CMakeLists.txt` 的最后一个 `fxstr_expect_failure` 之后追加：

```cmake
# concat() with no arguments cannot deduce the character type.
fxstr_expect_failure(FXSTR_CONCAT_EMPTY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr auto text = fxstr::concat();
    (void)text;
}
]=])

# concat() rejects mixed character types.
fxstr_expect_failure(FXSTR_CONCAT_MIXED_CHARACTER_TYPES SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr fxstr::fixed_wstring<1> wide = L"b";
    constexpr auto text = fxstr::concat(narrow, wide);
    (void)text;
}
]=])

# concat() rejects a character array that is not NUL-terminated.
fxstr_expect_failure(FXSTR_CONCAT_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto text = fxstr::concat(narrow, bad);
    (void)text;
}
]=])
```

Run: `cmake -S test/negative -B build-cmake/negative-ninja -G Ninja -DCMAKE_MAKE_PROGRAM=F:/ninja-win/ninja.exe -DCMAKE_CXX_COMPILER=g++ -DCMAKE_CXX_STANDARD=20`

Expected: 9 条 `rejected as expected`（原 6 条 + 新 3 条），退出码 0。若 `FXSTR_CONCAT_UNTERMINATED_ARRAY` 编译通过，说明 `check_terminator` 没被调用，或 `expects` 在常量求值里没有触发 `contract_violation()`。

- [ ] **Step 5: 加 p2 探针并注册**

`bench/probes/p2_concat_parts.cpp`

```cpp
// p2: the same content as p1, built with one fxstr::concat call over PARTS_N parts.
// -DPARTS_N=<n> selects the number of parts.
#include <fixed_string.hpp>

#include <cstddef>
#include <utility>

#ifndef PARTS_N
#define PARTS_N 32
#endif

template <std::size_t>
constexpr auto part() {
    return fxstr::fixed_string{"x"};
}

template <std::size_t... I>
constexpr auto build(std::index_sequence<I...>) {
    return fxstr::concat(part<I>()...);
}

static_assert(build(std::make_index_sequence<PARTS_N>{}).size() == PARTS_N);

int main() {
    return static_cast<int>(build(std::make_index_sequence<PARTS_N>{}).size() % 2);
}
```

在 `bench/measure.py` 的 `SYNTAX_PROBES` 里，紧跟 `p1_plus_chain_256` 之后加一行：

```python
    ("p2_concat_parts_256", "p2_concat_parts.cpp", [("PARTS_N", "256")]),
```

在 `OPS_PROBES` 里同样加一行（同样的元组）。

Run: `python bench/measure.py --label after-concat`

Expected:
- `p2_concat_parts_256` **≤ 1300 ms**（应接近 `p0_header_only` 的 1046 ms）。
- `p1_plus_chain_256` 仍然 ≤ 2200 ms。
- `p4_codegen` 的 `.text bytes` 仍不得高于基线 632。

- [ ] **Step 6: 提交**

```bash
git add include/fixed_string.hpp test/concat_test.cpp test/negative/CMakeLists.txt ci/header-check.cpp bench/probes/p2_concat_parts.cpp bench/measure.py bench/results/after-concat.md
git commit -m "feat: add fxstr::concat for single-pass variadic concatenation"
```

---

### Task 4: 文档、版本号与 CHANGELOG

**Files:**

- Modify: `xmake.lua`（`set_version("1.0.1")` → `set_version("1.1.0")`）
- Modify: `CMakeLists.txt`（`project(fxstr VERSION 1.0.1 LANGUAGES CXX)` → `1.1.0`）
- Modify: `ports/fxstr/vcpkg.json`（`"version": "1.0.1"` → `"1.1.0"`）
- Modify: `README.md`（`### Concatenation` 末尾、`## Differences from P3094R6` 表格）
- Modify: `README.zh-CN.md`（`### 拼接` 末尾、`## 与 P3094R6 的差异` 表格）
- Modify: `CHANGELOG.md`（新增 `## [1.1.0] - 2026-12-17`）

**Interfaces:**

- Consumes: Task 3 的 `fxstr::concat` 语义（三种参数、含字面量时 `consteval`、字符类型必须一致）。
- Produces: 无代码接口。

- [ ] **Step 1: 三处版本号同步到 1.1.0**

Run（PowerShell，逐行）：

```powershell
(Select-String -Path xmake.lua -Pattern 'set_version\("([^"]+)"\)').Matches[0].Groups[1].Value
(Select-String -Path CMakeLists.txt -Pattern 'project\(fxstr VERSION ([0-9.]+)').Matches[0].Groups[1].Value
(Select-String -Path ports/fxstr/vcpkg.json -Pattern '"version": "([^"]+)"').Matches[0].Groups[1].Value
```

Expected: 三行都输出 `1.1.0`（CI 的 `version consistency` 作业用同样的三个字段做比对）。

- [ ] **Step 2: CHANGELOG 新增 1.1.0 条目**

在 `CHANGELOG.md` 的 `## [1.0.1] - 2026-12-06` 之前插入：

```markdown
## [1.1.0] - 2026-12-17

### Added

- `fxstr::concat(...)`, a variadic concatenation that builds the result in a single pass.
  It accepts `fixed_string` operands, string literals and single characters; when any
  argument is a string literal the call is `consteval`, like the literal overloads of
  `operator+`. Chaining `operator+` copies the whole prefix at every step, so
  `concat(a, b, c)` is the linear alternative.

### Changed

- `operator+` and `substr()` now build their result in place, in one pass, instead of
  copying through a temporary array and the iterator-pair constructor. Signatures,
  `consteval` and `noexcept` are unchanged.
```

- [ ] **Step 3: README.md 加 `concat`**

在 `### Concatenation` 的示例代码块之后、`### Comparison` 之前插入：

```markdown
`fxstr::concat` joins any number of parts in a single pass, so the cost grows with the
total number of characters instead of the square of the chain length.

```cpp
template <class... Parts>
constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string and char parts
template <class... Parts>
consteval auto concat(const Parts&... parts) noexcept;   // when a part is a string literal
```

- Parts are `fixed_string`s, string literals or single characters; all of them must use
  the same character type, and there must be at least one.
- The result length is the sum of the part lengths, computed while compiling. The
  overload that takes a literal is `consteval`, like the literal overloads of `operator+`.

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```
```

在 `## Differences from P3094R6` 的表格里，`| Searching helpers | provided | not provided |` 之后加一行：

```markdown
| `concat(...)` | provided | not provided |
```

- [ ] **Step 4: README.zh-CN.md 同步**

在 `### 拼接` 的示例代码块之后、`### 比较` 之前插入：

```markdown
`fxstr::concat` 一次遍历拼出任意多个部分，开销随总字符数线性增长，而不是随链长平方增长。

```cpp
template <class... Parts>
constexpr auto concat(const Parts&... parts) noexcept;   // fixed_string 与单字符参数
template <class... Parts>
consteval auto concat(const Parts&... parts) noexcept;   // 参数含字符串字面量时
```

- 参数可以是 `fixed_string`、字符串字面量或单个字符，字符类型必须一致，且至少要有一个参数。
- 结果长度是各部分长度之和，在编译期算好。接收字面量的重载是 `consteval`，与 `operator+` 的字面量重载一致。

```cpp
constexpr fxstr::fixed_string<3> verb = "GET";
constexpr fxstr::fixed_string<7> suffix = " /index";
static_assert(fxstr::concat(verb, suffix) == "GET /index");
static_assert(fxstr::concat(verb, " /index", '?') == "GET /index?");
```
```

在 `## 与 P3094R6 的差异` 的表格里，`| 查找函数 | 提供 | 不提供 |` 之后加一行：

```markdown
| `concat(...)` | 提供 | 不提供 |
```

- [ ] **Step 5: 核对 README 里的示例真的能编译**

把上面两个 README 片段里的 `static_assert` 临时粘进 `ci/header-check.cpp` 末尾，跑一次编译检查；通过后**手动删除**临时加入的那几行（不要用 `git checkout -- ci/header-check.cpp`，那会丢掉 Task 3 的改动）。

Run: `g++ -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Werror -fsyntax-only ci/header-check.cpp`

Expected: 无输出，退出码 0。

- [ ] **Step 6: 提交**

```bash
git add xmake.lua CMakeLists.txt ports/fxstr/vcpkg.json README.md README.zh-CN.md CHANGELOG.md
git commit -m "docs: document fxstr::concat and bump the version to 1.1.0"
```

---

### Task 5: CI 手动 bench job

**Files:**

- Modify: `.github/workflows/ci.yml`

**Interfaces:**

- Consumes: Task 1 的 `bench/measure.py`（参数 `--label`）。
- Produces: 一个只在 `workflow_dispatch` 时运行的 `bench` job，把 `bench/results/` 作为 artifact 上传；**不做门禁**。

- [ ] **Step 1: 加 `bench` job**

在 `.github/workflows/ci.yml` 的最后一个 job 之后追加（保持两空格缩进，与现有 job 同级）：

```yaml
  # Manual benchmark run: measures compile time, expanded lines, peak constexpr ops and
  # object size with bench/measure.py. It never blocks a pull request.
  bench:
    name: bench (manual)
    runs-on: ubuntu-latest
    if: github.event_name == 'workflow_dispatch'

    steps:
      - uses: actions/checkout@v4

      - uses: actions/setup-python@v5
        with:
          python-version: '3.12'

      - name: Run the benchmark harness
        run: python bench/measure.py --label ci-${{ github.sha }}

      - name: Upload the results
        uses: actions/upload-artifact@v4
        with:
          name: bench-results
          path: bench/results/
```

- [ ] **Step 2: 文本核对（本机无 PyYAML，不做解析）**

Run（PowerShell）：

```powershell
Select-String -Path .github/workflows/ci.yml -Pattern '^\s{2}bench:|workflow_dispatch|bench/measure.py|upload-artifact'
```

Expected: 四处都能匹配到，且 `bench:` 与现有 job（`build:`、`version:` 等）同为两空格缩进。

- [ ] **Step 3: 提交**

```bash
git add .github/workflows/ci.yml
git commit -m "ci: add a manually triggered bench job"
```

---

## 完成标准

全部任务完成后，下面每一条都必须成立：

1. `python bench/measure.py --label final` 的结果满足：`p1_plus_chain_256` ≤ 2200 ms、`p2_concat_parts_256` ≤ 1300 ms、`p0_header_only` 与 `p3_substr_chain_48` 不高于基线 5%、`p4_codegen` 的 `.text bytes` 不高于基线 632（同一工作目录下测量）。
2. 编译检查与负向测试（C++20 12 条、C++23 14 条）在本地全绿；gtest 套件与四平台矩阵在 CI 全绿。
3. 头文件顶部三条零开销 `static_assert` 仍在；`spec_test.cpp` 的 `!std::is_default_constructible_v<text>` 断言未被破坏。
4. 版本号三处一致，均为 1.1.0。
5. 除新增 `fxstr::concat` 外，公开接口没有变化。
