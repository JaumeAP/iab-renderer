#!/bin/sh
# Build, test and check this repository. Every output goes into the scratch directory.
#
# Usage: tools/check.sh [quick|full|deep|weekly] <scratch-dir>
#
# Each tier runs everything of the tiers before it:
# quick (default, while working): formatting, spelling, Python lint, release library build,
#   unit tests whose inputs changed.
# full (the pre-commit hook): every unit test, static analysis, mypy --strict,
#   the shell lint of this folder's scripts, repository audit.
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
scratch=$1

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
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

echo "== library build (release)"
"$python" "$tools/build_lib.py" "$scratch"

if [ "$rank" -ge 1 ]; then
    echo "== unit tests (release, all)"
    "$python" "$tools/test_units.py" "$scratch" --all
else
    echo "== unit tests (release, changed only)"
    "$python" "$tools/test_units.py" "$scratch"
fi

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
    "$python" "$tools/build_lib.py" "$scratch" --mode asan
    "$python" "$tools/test_units.py" "$scratch" --mode asan --all

    echo "== semgrep (p/c, p/security-audit)"
    semgrep scan --config p/c --config p/security-audit --metrics=off --error --quiet src/lib include
fi

if [ "$rank" -ge 3 ]; then
    echo "== thread sanitizer build and unit tests (TSan, every report fatal)"
    "$python" "$tools/build_lib.py" "$scratch" --mode tsan
    "$python" "$tools/test_units.py" "$scratch" --mode tsan --all
fi

echo "== all checks passed ($tier)"
