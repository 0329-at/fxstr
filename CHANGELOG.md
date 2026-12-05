# Changelog

All notable changes to fxstr are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Removed

- The separate demo executable (`src/main.cpp`); the compile-time IPv4 example is shown in
  the README and the self-test plus examples cover the same functionality.

### Changed

- README restructured and rewritten in both languages: consistent section order, stable
  anchors, and a table of CI-verified configurations.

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
