#!/usr/bin/env python3
"""Formatting check: every tracked C and C++ source must match .clang-format with no change.

Usage: format_check.py

Runs clang-format --dry-run --Werror over the git index. Fails when clang-format is
missing, when a source would change, or when no source is found.
"""

import shutil
import subprocess
import sys

import incremental as inc

SUFFIXES = (".h", ".cpp", ".mm")
# The verdict depends on the formatter's rules, so the version is pinned. Update it with the formatter.
CLANG_FORMAT_VERSION = "23.1.5"


def main(_argv: list[str]) -> None:
    clang_format = shutil.which("clang-format")
    if clang_format is None:
        sys.exit("error: clang-format is not installed; the formatting check cannot run")
    listed = subprocess.run(
        ["git", "-C", inc.REPO, "ls-files", "-z"], capture_output=True, text=True, check=True
    ).stdout.split("\0")
    sources = [p for p in listed if p.endswith(SUFFIXES)]
    if not sources:
        sys.exit("error: no tracked C or C++ source found")
    version = subprocess.run(
        [clang_format, "--version"], capture_output=True, text=True, check=True
    ).stdout.strip()
    if f"version {CLANG_FORMAT_VERSION}" not in version:
        sys.exit(f"error: clang-format must be {CLANG_FORMAT_VERSION}, found: {version}")
    failing: list[str] = []
    for src in sources:
        result = subprocess.run(
            [clang_format, "--style=file", "--dry-run", "--Werror", src],
            cwd=inc.REPO, check=False, capture_output=True, text=True,
        )
        if result.returncode != 0:
            failing.append(src)
    print(f"format ({version}): {len(sources)} sources, matching {len(sources) - len(failing)}, "
          f"changed by clang-format {len(failing)}")
    if failing:
        sys.exit("format check failed: " + " ".join(failing))


if __name__ == "__main__":
    main(sys.argv[1:])
