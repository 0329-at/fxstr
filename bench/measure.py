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
    ("p2_concat_parts_256", "p2_concat_parts.cpp", [("PARTS_N", "256")]),
    ("p3_substr_chain_48", "p3_substr_chain.cpp", [("SUB_N", "48")]),
    ("p5_empty", "p5_empty.cpp", []),
]

OPS_PROBES = [
    ("p1_plus_chain_256", "p1_plus_chain.cpp", [("CHAIN_N", "256")]),
    ("p2_concat_parts_256", "p2_concat_parts.cpp", [("PARTS_N", "256")]),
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
    try:
        proc = subprocess.run(args, capture_output=True, encoding="utf-8",
                              errors="replace", timeout=timeout, cwd=ROOT)
    except subprocess.TimeoutExpired as exc:
        command = " ".join(str(arg) for arg in args)
        raise SystemExit(f"command timed out after {timeout} s: {command}") from exc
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
            for follow in lines[index + 1:]:
                fields = follow.split()
                if not fields:
                    break
                if fields[0] == "Total" and len(fields) >= 2:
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
        obj_bytes, text_bytes = objects.get(row["id"], (None, None))
        alloc = mem.get(row["id"])
        lines.append(
            f"| {row['id']} | {row['compile_ms']:.0f} | {row['lines']} | "
            f"{peak if peak is not None else 'n/a'} | "
            f"{text_bytes if text_bytes is not None else 'n/a'} | "
            f"{obj_bytes if obj_bytes is not None else 'n/a'} | "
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
