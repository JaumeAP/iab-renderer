#!/usr/bin/env python3
"""Repository audit on the git index (not the working tree).

Usage: audit.py

Fails on:
- excluded material tracked (test vectors, media, archives, keys, build folders);
- credential patterns (private keys, GitHub tokens), reported by file and line only;
- files above the size limit.

Known gaps, reported as not implemented and never as passed: owner copyright and
licence lines (the repository does not declare their text yet) and the product
checks (no product is built here yet).
"""

import re
import subprocess
import sys

import incremental as inc

SIZE_LIMIT = 1024 * 1024  # bytes
EXCLUDED: list[tuple[re.Pattern[str], str]] = [
    (re.compile(r"\.bin$"), "test vector"),
    (re.compile(r"\.(wav|raw|dtsx|aiff|mp3|mov|mp4)$"), "media"),
    (re.compile(r"\.(a|dylib|zip|tar|gz|tgz|dmg|7z)$"), "archive or binary"),
    (re.compile(r"\.(pem|key|p12|keychain|keychain-db)$"), "key material"),
    (re.compile(r"(^|/)(build|DerivedData)/"), "build folder"),
]
CREDENTIALS: list[tuple[re.Pattern[bytes], str]] = [
    (re.compile(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----"), "private key"),
    (re.compile(rb"gh[pousr]_[A-Za-z0-9]{36,}"), "GitHub token"),
    (re.compile(rb"github_pat_[A-Za-z0-9_]{22,}"), "GitHub token"),
]


def index_files() -> list[str]:
    """Return the repository paths in the git index."""
    listed = subprocess.run(
        ["git", "-C", inc.REPO, "ls-files", "-z"], capture_output=True, text=True, check=True
    ).stdout.split("\0")
    return [p for p in listed if p]


def staged_content(path: str) -> bytes:
    """Return the bytes of a file as staged in the git index."""
    return subprocess.run(
        ["git", "-C", inc.REPO, "show", ":" + path], capture_output=True, check=True
    ).stdout


def main(_argv: list[str]) -> None:
    problems: list[str] = []
    files = index_files()
    for path in files:
        for pattern, label in EXCLUDED:
            if pattern.search(path):
                problems.append(f"{path}: tracked {label}")
        content = staged_content(path)
        if len(content) > SIZE_LIMIT:
            problems.append(f"{path}: {len(content)} bytes, above the {SIZE_LIMIT}-byte limit")
        for credential, label in CREDENTIALS:
            for match in credential.finditer(content):
                line = content.count(b"\n", 0, match.start()) + 1
                problems.append(f"{path}:{line}: {label} pattern")

    print(f"audit: {len(files)} tracked files, {len(problems)} problems")
    print("not implemented: owner copyright and licence lines (no declared text yet)")
    print("not implemented: product audit (no shipped product is built from this repository)")
    for problem in problems:
        print(f"problem: {problem}")
    if problems:
        sys.exit("audit failed")


if __name__ == "__main__":
    main(sys.argv[1:])
