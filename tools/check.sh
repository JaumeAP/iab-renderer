#!/bin/sh
# Build, test and check this repository. Every output goes into the scratch directory.
#
# Usage: tools/check.sh [quick|full|deep|weekly] <scratch-dir>
#
# Each tier runs everything of the tiers before it:
# quick (default, while working): formatting, spelling, Python lint, the CMake release build of
#   the libraries and the Catch2 unit tests (incremental), every unit test under CTest.
# full (the pre-commit hook): static analysis, mypy --strict, the shell lint of this folder's
#   scripts, repository audit.
# deep (manual): the ASan and UBSan build and every unit test, then semgrep.
# weekly (manual, scheduled): the TSan build and every unit test.
#
# Steps stop at the first failure. An optional tool that is not installed is reported
# as skipped, never as passed.

set -eu
export PYTHONDONTWRITEBYTECODE=1

tier=quick
case "${1:-}" in
    quick | full | deep | weekly)
        tier=$1
        shift
        ;;
esac
if [ $# -ne 1 ]; then
    echo "usage: tools/check.sh [quick|full|deep|weekly] <scratch-dir>" >&2
    exit 2
fi
mkdir -p "$1"
# Absolute before the cd below, so a relative argument stays where the caller meant it.
scratch=$(cd "$1" && pwd)

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
# A scratch directory belongs to one repository root: objects and stamps hold relative paths,
# so another tree would reuse them. Refuse instead of mixing trees.
if [ ! -e "$scratch/root.txt" ]; then
    printf '%s\n' "$root" > "$scratch/root.txt"
fi
owner=$(head -n 1 "$scratch/root.txt")
if [ "$owner" != "$root" ]; then
    echo "error: scratch $scratch belongs to $owner, not $root; use another scratch directory" >&2
    exit 2
fi
python=/usr/bin/python3
tools=$root/tools

case $tier in
    quick) rank=0 ;;
    full) rank=1 ;;
    deep) rank=2 ;;
    weekly) rank=3 ;;
esac

echo "== formatting"
"$python" "$tools/format_check.py"

echo "== spelling (codespell)"
codespell README.md tools .githooks

echo "== python lint (ruff)"
ruff check --no-cache tools

# Configure (Apple clang through xcrun, Ninja, -O2, warnings as errors), build incrementally and run every Catch2 test
# executable with CTest, in <scratch>/cmake-<name>. Catch2 3 is found through CMAKE_PREFIX_PATH (environment).
cmake_build_and_test() {
    build_dir=$scratch/cmake-$1
    shift
    # -O2 without a build type: NDEBUG stays undefined, so the assertions of the library run in the tests.
    cmake -S "$root" -B "$build_dir" -G Ninja -DCMAKE_CXX_FLAGS=-O2 \
        -DCMAKE_C_COMPILER="$(xcrun -f clang)" -DCMAKE_CXX_COMPILER="$(xcrun -f clang++)" \
        -DCMAKE_OSX_SYSROOT="$(xcrun --show-sdk-path)" -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DIABLIB_STRICT_WARNINGS=ON "$@" >/dev/null
    cmake --build "$build_dir"
    ctest --test-dir "$build_dir" --no-tests=error --output-on-failure -j 4
}

echo "== library build and unit tests (release, CTest)"
cmake_build_and_test release

if [ "$rank" -ge 1 ]; then
    echo "== static analysis"
    "$python" "$tools/analyze.py" "$scratch"

    echo "== python types (mypy --strict)"
    mypy --strict --cache-dir "$scratch/mypy" "$tools"/*.py

    echo "== shell lint (shellcheck)"
    if command -v shellcheck >/dev/null 2>&1; then
        shellcheck tools/check.sh tools/setup-hooks.sh .githooks/pre-commit
    else
        echo "shellcheck: not installed, skipped"
    fi

    echo "== repository audit"
    "$python" "$tools/audit.py"
fi

if [ "$rank" -ge 2 ]; then
    echo "== sanitizer build and unit tests (ASan, UBSan, every report fatal)"
    cmake_build_and_test asan -DIABLIB_SANITIZE=asan

    echo "== semgrep (p/c, p/security-audit)"
    # Settings, log and version cache go into the scratch directory, not the home folder.
    mkdir -p "$scratch/semgrep"
    SEMGREP_SETTINGS_FILE="$scratch/semgrep/settings.yml" \
    SEMGREP_LOG_FILE="$scratch/semgrep/semgrep.log" \
    SEMGREP_VERSION_CACHE_PATH="$scratch/semgrep/version-cache" \
        semgrep scan --config p/c --config p/security-audit --metrics=off --error --quiet src/lib include
fi

if [ "$rank" -ge 3 ]; then
    echo "== thread sanitizer build and unit tests (TSan, every report fatal)"
    cmake_build_and_test tsan -DIABLIB_SANITIZE=tsan
fi

echo "== all checks passed ($tier)"
