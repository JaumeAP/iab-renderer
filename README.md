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

The tools need the Xcode command-line tools only (`xcrun`, `clang++`, `nm`, `libtool`,
`xctest`) and `/usr/bin/python3`. Every output goes into a scratch directory given as the
argument; nothing is written into the repository.

1. Run `tools/setup-hooks.sh` once per clone. It sets `core.hooksPath` to `.githooks`, so
   the pre-commit hook runs `tools/check.sh --full`.
2. `tools/check.sh <scratch-dir>`: quick check while working. It runs the formatting check
   (`.clang-format`), the incremental library build, and the unit tests whose inputs changed.
3. `tools/check.sh --full <scratch-dir>`: full check, also run by the pre-commit hook. It adds
   every unit test, the static analyzer, the ASan and UBSan build and tests, and the audit of
   the git index.

Each step is one script: `tools/build_lib.py`, `tools/test_units.py` (`--all`, `--only PATH`,
`--sanitize`), `tools/analyze.py`, `tools/format_check.py`, `tools/audit.py`. Shared
incremental helpers are in `tools/incremental.py`. The pre-commit hook uses the directory in
`IAB_CHECK_SCRATCH`, or `iab-renderer-check` under the temporary folder.

The GoogleTest sources and the `HrirSet_Test.mm` unit test are reported as not implemented, and
never as passed.

# Dependencies

The library has no runtime dependencies.

The following development dependencies exist:

* [GoogleTest](https://github.com/google/googletest) (unit tests)
* [Doxygen](https://www.doxygen.nl/) (documentation)
