# Changelog

All notable changes to fxstr are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.5.0] - 2026-12-06

### Removed

- `fxstr::to_fixed<N>()`, the runtime factory (breaking). Runtime construction uses the
  iterator constructor: `fxstr::fixed_string<N>(begin, end)`.

### Changed

- The README runtime example builds values with the iterator constructor directly, and the
  API and P3094R6 comparison tables no longer list a factory.

## [1.4.0] - 2026-12-05

### Removed

- `fxstr::hash`, the constexpr FNV-1a helper. The `std::hash` specialization remains and
  still produces the same value as `std::hash<std::string_view>`; the header now uses the
  standard library only. Use `std::hash` with `std::unordered_map`/`std::unordered_set`, and
  compare `view()` in constant expressions.

### Changed

- Both READMEs were revised: the storage and layout description now explains the
  consequences instead of listing properties, the API table is grouped by use, and the
  wording follows common project documentation practice.

## [1.3.0] - 2026-12-05

### Added

- Searching helpers that mirror `std::string_view`: `starts_with`, `ends_with`, `contains`,
  `find`, `rfind`, `compare` and `npos` (extensions over P3094R6).
- `fxstr::hash`, a constexpr FNV-1a hash for constant evaluation, next to the existing
  `std::hash` specialization, which stays interchangeable with `string_view`.
- `fxstr::to_fixed<N>()`, a runtime factory accepting a `string_view` or a string literal.

### Changed

- Minimum compiler versions raised to GCC 13.1, Clang 19.1, MSVC 19.27 (VS 2019 16.7) and
  Apple Clang 17.0 (Xcode 16.3), all of which implement alias-template CTAD (P1814R0).
  Sizes of literals are therefore deduced everywhere (`fxstr::fixed_string s = "abc";`),
  and the note about writing them explicitly is gone.
- The configure-time probe in `xmake.lua` also verifies alias-template CTAD and reports
  `fxstr requires C++20 with alias-template CTAD (GCC 13+, Clang 19+, MSVC 19.27+)`.
- CI replaces the GCC 11 / Clang 14 job with dedicated GCC 13 and Clang 19 jobs.
- Both READMEs were restructured and shortened: duplicated tables were merged into the
  requirements section, and the compile-time semantics now live with the usage example.

### Removed

- The separate demo executable (`src/main.cpp`); the compile-time IPv4 example is shown in
  the README and the self-test plus examples cover the same functionality.

## [1.2.0] - 2026-12-05

### Added

- CMake package config: `find_package(fxstr CONFIG)` now works after
  `cmake --install`, with a version file and a `fxstr.pc` for pkg-config. Installation
  is skipped automatically when fxstr is consumed via `add_subdirectory`/FetchContent.
- Version macros `FXSTR_VERSION_MAJOR`, `FXSTR_VERSION_MINOR`, `FXSTR_VERSION_PATCH`,
  `FXSTR_VERSION`, plus `fxstr::version` as a `std::string_view`.
- `FXSTR_ASSERT(condition)` to route contract checks through a custom handler, and
  `FXSTR_NO_CHECKS` to compile the checks out entirely.
- The header now compiles with exceptions disabled (`-fno-exceptions`, MSVC
  `/EHs-c-`): `at()` terminates instead of throwing in that configuration.
- vcpkg overlay port under `ports/fxstr/`.
- `ci/header-check.cpp` and a `find_package`/pkg-config consumer project, both built by
  CI.

### Changed

- CI now also covers the documented minimum compiler versions (GCC 11, Clang 14),
  `-fno-exceptions` with and without `FXSTR_NO_CHECKS`, and ASan/UBSan builds.
- `xmake install` additionally installs `LICENSE` and `COPYRIGHT`.

### Fixed

- `test/main.cpp` no longer uses `try`/`catch` when exceptions are disabled.
- GCC 11 + PIE builds: `detail::expects` and `at()` no longer contain `throw` expressions
  inside constexpr functions, which made the linker reject the build with
  `warning: creating DT_TEXTREL in a PIE` / `relocation against '_ZTIPKc'`.

## [1.1.0] - 2026-12-05

### Added

- The library is now called **fxstr** (the namespace keeps the same name). The GitHub
  repository moved to `https://github.com/0329-at/fxstr`; the old URL redirects.
- Compile-time IPv4 parser as the demo and hero example.
- `substr<Pos, Count = N - Pos>()` and range/iterator construction documentation.
- CMake `INTERFACE` target `fxstr::fxstr` (FetchContent friendly).
- Minimum compiler version table: GCC 11.1, Clang 14.0, MSVC 19.30, Apple Clang 15.0.

### Changed

- Literal construction, comparison and concatenation are `consteval`, following
  P3094R6; runtime code copies constants or builds strings from iterators.

## [1.0.0] - 2026-11-08

### Added

- First public release: a zero-dependency, header-only fixed-capacity string for
  C++20, following the P3094R6 interface.
- Literal, iterator, range and character-pack construction; `size`, `length`,
  `max_size` and `empty` as `std::integral_constant` values; NUL-terminated storage;
  concatenation, comparison, `std::hash`, `std::formatter`, stream output.
- xmake build (library, demo, tests, examples), CMake support, CI on GCC/Clang/MSVC.
