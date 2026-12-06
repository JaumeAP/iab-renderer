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

The build and test tools need Xcode, not only the command-line tools: `xctest` is found only in
`Xcode.app`. They also need `xcrun`, `clang++`, `nm`, `libtool` and `/usr/bin/python3`. The checks also need these tools on the `PATH`: `codespell`,
`ruff`, `mypy` and `clang-format` for every tier that runs them, `semgrep` for `deep` and
`weekly`. `shellcheck` is optional: `full` reports it as skipped when it is missing. Every output
goes into a scratch directory given as the argument; nothing is written into the repository.

1. Run `tools/setup-hooks.sh` once per clone. It sets `core.hooksPath` to `.githooks`, so
   the pre-commit hook runs `tools/check.sh full`.
2. `tools/check.sh [quick] <scratch-dir>`: quick check while working. It runs the formatting
   check (`.clang-format`), codespell, ruff, the incremental release library build, and the
   unit tests whose inputs changed.
3. `tools/check.sh full <scratch-dir>`: pre-commit check. It adds every unit test, the static
   analyzer, mypy `--strict`, shellcheck (skipped when not installed), and the audit of the git
   index.
4. `tools/check.sh deep <scratch-dir>`: manual. It adds the ASan and UBSan build and every unit
   test, then semgrep (`p/c`, `p/security-audit`, needs network).
5. `tools/check.sh weekly <scratch-dir>`: manual, scheduled. It adds the TSan build and every
   unit test.

Each tier runs everything of the tiers before it. Each step is one script: `tools/build_lib.py`
and `tools/test_units.py` (`--mode {release,asan,tsan}`, `--all`, `--only PATH`), `tools/analyze.py`,
`tools/format_check.py`, `tools/audit.py`. Shared
incremental helpers are in `tools/incremental.py`. The pre-commit hook uses the directory in
`IAB_CHECK_SCRATCH`, or `iab-renderer-check` under the temporary folder.

The `HrirSet_Test.mm` unit test is reported as not implemented, and never as passed. The GoogleTest
sources build with the shim in `tests/GoogleTest_Unit_Tests/gtest_xctest` into one bundle that
every tier runs.

# Dependencies

The library has no runtime dependencies.

The following development dependencies exist:

* [GoogleTest](https://github.com/google/googletest) (the sources in `tests/GoogleTest_Unit_Tests`
  target it. The repository ships a minimal GoogleTest-compatible shim for that tree.)
* [Doxygen](https://www.doxygen.nl/) (documentation)
