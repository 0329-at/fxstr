<!-- SPDX-License-Identifier: LicenseRef-MITNC-1.1 -->
<!-- Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE -->
<!-- Copyright (c) 2026 0329-at -->
# Changelog

All notable changes to fxstr are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Negative compile tests for reversed literal comparisons, `!=`, relational operators,
  reversed concatenation, and literal construction/comparison from run-time arrays.

### Changed

- README now states the P3094R6 `consteval` boundary explicitly: every overload taking
  a character array is immediate, while run-time operations remain `constexpr`.

## [1.2.0] - 2026-12-30

### Added

- Tests for iterator-constructor length mismatches, unterminated arrays in literal
  construction/concatenation/comparison, and misuse of `consteval` overloads.
- A minimum-toolchain CI job for GCC 13.
- The `Rights-Reserved` TDM notice in every source, build and documentation file that
  already carried an SPDX identifier.

### Changed

- Relicensed from MIT to the MIT + No Capture License (MITNC-1.1). `LICENSE` now holds
  the MITNC-1.1 text with the project's copyright line; every source file now carries
  `LicenseRef-MITNC-1.1` together with the `Rights-Reserved` TDM notice from the
  MITNC-1.1 adoption guide. MITNC-1.1 grants MIT-style permissions to everyone except
  "Excluded Parties": entities whose Controlled Group trains a
  general-purpose or foundation model on publicly available third-party works and then
  restricts lawful research on that model or gates a frontier model to an exclusive
  group. It is a source-available license derived from MIT, not an OSI-approved
  open-source license. Releases up to and including v1.1.0 were published under the MIT
  License and remain available under those terms.
- `README.md` and `README.zh-CN.md` rewritten around installation, package consumption,
  typical scenarios and everyday usage instead of implementation details.
- CMake `FetchContent` dependencies are pinned to release archives with SHA-256 checks,
  and the negative compile project is configured with the same compiler and flags as the
  main build.
- Copying a single header now explicitly requires shipping `LICENSE` and `COPYRIGHT`
  with it.

### Fixed

- The header compiles with `-fno-char8_t` / `/Zc:char8_t-`; `fixed_u8string` is omitted
  when `char8_t` is unavailable.
- The generated `fxstr.pc` derives its prefix from the installed location, including
  multiarch libdirs such as `lib/x86_64-linux-gnu`.

## [1.1.0] - 2026-12-18

### Added

- `fxstr::concat(...)`, a variadic concatenation that builds the result in a single pass.
  It accepts `fixed_string` operands, character arrays (string literals or array variables)
  and single characters; when any argument is a character array the call is `consteval`,
  like the literal overloads of `operator+`. Chaining `operator+` copies the whole prefix at
  every step, so `concat(a, b, c)` is the linear alternative.
- A CMake build alongside xmake: `CMakeLists.txt` builds the library, the GoogleTest suite
  and the examples and registers them with CTest. GoogleTest 1.17.0 and fmt 12.2.1 are used
  from the system when `find_package` finds them and fetched with `FetchContent` otherwise.
  Tests and examples are on by default only when fxstr is the top-level project. The
  install step writes the header, the `fxstr::fxstr` package config, its version file and a
  relocatable `fxstr.pc`. A `cmake` CI job builds, tests, installs and consumes the package
  through `find_package(fxstr CONFIG)` and pkg-config.

### Fixed

- `operator<<` writes the string through `view()` instead of `c_str()`, so embedded `'\0'`
  characters are printed like any other character, as P3094R6 requires. `std::format` and
  `std::ostream` now agree on strings that contain a terminator in the middle.
- `substr<Pos, Count>` checks `Count <= N - Pos` instead of `Pos + Count <= N`. The old
  condition wrapped for a huge `Count` and let the rejection degrade into an instantiation
  error; two negative compile tests cover the out-of-range and overflowing `Count` cases.

### Changed

- `operator+` and `substr()` now build their result in place, in one pass, instead of
  copying through a temporary array and the iterator-pair constructor. Signatures,
  `consteval` and `noexcept` are unchanged.
- The examples print with `fmt::println` instead of `std::cout << fmt::format(...)` and
  no longer include `<iostream>`. They print through `fmt` rather than `std::format`, so
  a C++20 toolchain without `<format>` can build them; the test suite links `fmt` too and
  covers strings with embedded `'\0'`. `fmt` and GoogleTest are optional development
  dependencies fetched by xmake; the header-only library itself stays zero-dependency.
- The `cxxstd` option is gone: the library, tests and examples are built as C++20. The
  CI workflow keeps the four-platform build matrix, the no-exceptions pair, the negative
  compile tests and the sanitizers, and adds a CMake job.
- Comments in the header, tests and examples were trimmed and corrected, and the three
  test files that lacked the SPDX header now carry it like the rest.

### Removed

- The vcpkg overlay port (`ports/fxstr/`). The library is consumed through xmake, CMake
  (`add_subdirectory`, `FetchContent` or `find_package`) or as a single header.
- C++23 support: `std::from_range` construction and its deduction guide, the C++23 CI
  job, and the `__cplusplus > 202302L` branches (`[[nodiscard("reason")]]`, deleted
  allocation with a message). C++20 is the baseline.
- Freestanding support: the `__STDC_HOSTED__` branches, the deleted `at()` in
  freestanding builds and `ci/freestanding-check.cpp`. The standard library exposes
  `<string_view>` and friends to freestanding code only from C++23 on.
- `bench/` (the compile-time measurement harness and its results), the manual bench CI
  job, `ci/header-check.cpp` and the design notes under `docs/`.

## [1.0.1] - 2026-12-06

### Fixed

- The iterator-pair constructor accepts single-pass input iterators again: the length is
  now verified while copying instead of being measured with `std::distance`, so the input
  is traversed exactly once.
- `std::from_range` construction no longer requires a sized range; any `input_range` of
  the right character type is accepted.
- The constructors now enforce the constraints from the proposal: the per-character form
  rejects pointer arguments, the iterator form requires `iter_value_t<It>` to be `charT`,
  and the range form requires `range_value_t<R>` to be `charT`.
- A freestanding build deletes `at()`, as the proposal's `// freestanding-deleted` note
  requires, and no longer includes `<ostream>` or `<stdexcept>`.
- Writing a `char8_t`, `char16_t` or `char32_t` string to a stream now produces one
  explicit `static_assert` message instead of an overload-resolution dump.

### Added

- GoogleTest suite under `test/` (construction, element access, searching, interop, and a
  spec test for the member types and signatures), installed by xmake; the examples are now
  unit symbols, an HTTP request line parser and a runtime dispatch table.
- `test/negative/`, a CMake project that fails to configure when any misuse it contains
  starts compiling, and `test/search_differential_test.cpp`, which checks the search
  helpers against `std::string_view` on random input.
- `ci/freestanding-check.cpp`, compiled with `-ffreestanding` in CI.
- `--cxxstd=c++20|c++23|c++26` option to build the tests and examples with another
  standard, and a C++23 CI job that exercises the `std::from_range` constructor.

### Changed

- README and README.zh-CN.md rewritten with the same structure, wording and verified
  output; the API section now documents every member in the style of cppreference.

### Removed

- The `FXSTR_VERSION*` macros and `fxstr::version`. The project version lives in
  `xmake.lua` and `CMakeLists.txt` only.

## [1.0.0] - 2026-12-06

### Added

- Header-only `fxstr::basic_fixed_string<CharT, N>` and its aliases `fixed_string<N>`,
  `fixed_u8string<N>`, `fixed_u16string<N>`, `fixed_u32string<N>` and `fixed_wstring<N>`,
  following the P3094R6 interface: literal, iterator, range and character-pack
  construction, NUL-terminated storage, `size`/`length`/`max_size`/`empty` as
  `std::integral_constant` values, `data`/`c_str`/`view`, implicit conversion to
  `std::string_view`, concatenation, comparison, `std::hash` and `std::formatter`.
- `consteval` literal construction, comparison and concatenation, as specified by the
  proposal; the length is deduced from the initializer (`fxstr::fixed_string s = "abc";`).
- Extensions over P3094R6: `substr<Pos, Count = N - Pos>()` and the `std::string_view`
  searching helpers `starts_with`, `ends_with`, `contains`, `find`, `rfind`, `compare`
  and `npos`.
- `FXSTR_VERSION_MAJOR`, `FXSTR_VERSION_MINOR`, `FXSTR_VERSION_PATCH`,
  `FXSTR_VERSION` and `fxstr::version` as a `std::string_view`.
- `FXSTR_ASSERT(condition)` to route contract checks through a custom handler, and
  `FXSTR_NO_CHECKS` to compile the checks out entirely.
- CMake package config: `find_package(fxstr CONFIG)` after `cmake --install`, with a
  version file and a relocatable `fxstr.pc` for pkg-config. Installation is skipped when
  fxstr is consumed through `add_subdirectory`/FetchContent.
- vcpkg overlay port under `ports/fxstr/`.
- xmake, CMake and single-header integration, plus examples, a self-test and the
  `ci/header-check.cpp` compile check used by CI.

### Notes

- Requires C++20 and class template argument deduction for alias templates (P1814R0):
  GCC 13.1, Clang 19.1, MSVC 19.27, Apple Clang 17.0 or newer.
- The header uses the standard library only. `std::format` support is enabled when it is
  available and skipped otherwise.
- The class compiles with exceptions disabled; `at()` terminates instead of throwing in
  that configuration.
