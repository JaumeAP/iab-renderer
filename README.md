# Introduction

IABLib is a C++ library for creating, parsing and rendering IAB essence, as
specified in SMPTE ST 2098-2.

# License

See [LICENSE](./LICENSE).

# Documentation

Documentation is provided inline using [Doxygen](https://www.doxygen.nl/)
conventions. The build system can generate an HTML rendering.

# Examples

The [unit tests](./tests) and the [render-to-files application](./src/apps/)
illustrate the use of the library.

# Build and checks

The library, the sample application and the unit tests build with CMake. The unit tests use
[Catch2](https://github.com/catchorg/Catch2) v3, found with `find_package(Catch2 3)`, and run
under CTest: one executable per test source, `tests/Unit_Tests` (the renderer and stream tests of
this fork) and `tests/Upstream_Unit_Tests` (the unit tests of upstream), each one CTest test. The
tests write their files into a folder of the build tree, never into the current directory. On
macOS, with Apple clang and Ninja:

```sh
cmake -S . -B <build-dir> -G Ninja -DCMAKE_C_COMPILER="$(xcrun -f clang)" \
  -DCMAKE_CXX_COMPILER="$(xcrun -f clang++)" -DCMAKE_OSX_SYSROOT="$(xcrun --show-sdk-path)" \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_PREFIX_PATH=<Catch2-prefix>
cmake --build <build-dir>
ctest --test-dir <build-dir> --output-on-failure
```

Options: `-DIABLIB_STRICT_WARNINGS=ON` treats the warnings of the checks as errors on the
libraries and the tests; `-DIABLIB_SANITIZE=asan` (AddressSanitizer and UndefinedBehaviorSanitizer)
or `-DIABLIB_SANITIZE=tsan` (ThreadSanitizer) builds everything with a sanitizer, every report
fatal. `-DBUILD_TESTING=OFF` leaves the tests out; they are built only when IABLib is the top-level
project. `-DIAB_SHIPPED_CONFIG_TESTS=ON` also runs the two tests (basic and stress) that load and
render every file of `configurations/` (they are always built, but registered with CTest only with this option).
`cmake --install <build-dir> --prefix <prefix>` installs the CMake package `IABLib`
(targets `IABLib::core` and `IABLib::renderer`, the configurations in `share/IABLib/configurations`).

The checks need `xcrun`, Apple clang, CMake, Ninja, Catch2 v3 (through the `CMAKE_PREFIX_PATH`
environment variable when it is not in a default prefix) and `/usr/bin/python3`. They also need
these tools on the `PATH`: `codespell`, `ruff`, `mypy` and `clang-format` for every tier that runs
them, `semgrep` for `deep` and `weekly`. `shellcheck` is optional: `full` reports it as skipped
when it is missing. Every output goes into a scratch directory given as the argument; nothing is
written into the repository.

1. Run `tools/setup-hooks.sh` once per clone. It sets `core.hooksPath` to `.githooks`, so
   the pre-commit hook runs `tools/check.sh full`.
1. `tools/check.sh [quick] <scratch-dir>`: quick check while working. It runs the formatting
   check (`.clang-format`), codespell, ruff, then the CMake release build (warnings as errors,
   incremental) and every unit test under CTest.
1. `tools/check.sh full <scratch-dir>`: pre-commit check. It adds the static analyzer, mypy
   `--strict`, shellcheck (skipped when not installed), and the audit of the git index.
1. `tools/check.sh deep <scratch-dir>`: manual. It adds the ASan and UBSan build and every unit
   test, then semgrep (`p/c`, `p/security-audit`, needs network).
1. `tools/check.sh weekly <scratch-dir>`: manual, scheduled. It adds the TSan build and every
   unit test.

Each tier runs everything of the tiers before it. The CMake builds go into
`<scratch-dir>/cmake-{release,asan,tsan}`. The other steps are one script each:
`tools/analyze.py`, `tools/format_check.py`, `tools/audit.py`, with shared incremental helpers in
`tools/incremental.py`. The pre-commit hook uses the directory in `IAB_CHECK_SCRATCH`, or
`iab-renderer-check` under the temporary folder.

# Dependencies

The library has no runtime dependencies.

The following development dependencies exist:

- [Catch2](https://github.com/catchorg/Catch2) v3 (unit tests, under CTest)
- [CMake](https://cmake.org/) and [Ninja](https://ninja-build.org/) (build)
- [Doxygen](https://www.doxygen.nl/) (documentation)
