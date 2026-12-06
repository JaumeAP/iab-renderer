#!/bin/sh
# Build, test and check this repository. Every output goes into the scratch directory.
#
# Usage: tools/check.sh [--full] <scratch-dir>
#
# Quick (default), while working: formatting check, incremental library build,
# and the unit tests whose inputs changed.
# Full (the pre-commit hook): quick, then every unit test, the static analyzer,
# the ASan and UBSan build and tests, and the repository audit.
#
# Steps stop at the first failure.

set -eu

full=0
if [ "${1:-}" = "--full" ]; then
    full=1
    shift
fi
if [ $# -ne 1 ]; then
    echo "usage: tools/check.sh [--full] <scratch-dir>" >&2
    exit 2
fi
scratch=$1

root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
python=/usr/bin/python3
tools=$root/tools

echo "== formatting"
"$python" "$tools/format_check.py"

echo "== library build (release)"
"$python" "$tools/build_lib.py" "$scratch"

if [ "$full" -eq 1 ]; then
    echo "== unit tests (release, all)"
    "$python" "$tools/test_units.py" "$scratch" --all
else
    echo "== unit tests (release, changed only)"
    "$python" "$tools/test_units.py" "$scratch"
fi

if [ "$full" -eq 1 ]; then
    echo "== static analysis"
    "$python" "$tools/analyze.py" "$scratch"

    echo "== sanitizer build and unit tests (ASan, UBSan, every report fatal)"
    "$python" "$tools/build_lib.py" "$scratch" --sanitize
    "$python" "$tools/test_units.py" "$scratch" --sanitize --all

    echo "== repository audit"
    "$python" "$tools/audit.py"
fi

echo "== all checks passed ($([ "$full" -eq 1 ] && echo full || echo quick))"
