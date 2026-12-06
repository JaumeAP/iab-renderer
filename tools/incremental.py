#!/usr/bin/env python3
"""Shared helpers of the incremental build and test tools.

Staleness rules:
- An object is compiled only when its source, a header listed in its dependency
  file, or the compile flags (recorded in a stamp) are newer than it.
- A program or archive is linked only when one of its inputs, or the program
  itself, is newer.
- A generated file (Info.plist, stamps) is rewritten only when its content changes.
An unchanged tree compiles zero files.

Ceiling: header dependencies come from the compiler's -MMD output, so an object
that has never been compiled cannot yet know its headers; it is compiled once
and its dependency file is then used.
"""

from __future__ import annotations

import os
import subprocess
from collections.abc import Callable, Sequence
from concurrent.futures import ThreadPoolExecutor
from typing import TypeVar

T = TypeVar("T")
R = TypeVar("R")

REPO: str = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WARNING_FLAGS: list[str] = [
    "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Wsign-conversion", "-Werror",
]
LANGUAGE_FLAGS: list[str] = ["-std=c++17", "-arch", "arm64", "-mcpu=native"]
RELEASE_FLAGS: list[str] = ["-O2"]
# Each mode: its compile and link flags, and the sanitizer runtime that the xctest host needs
# (None when the mode has no runtime). Mode names are also the scratch folder names.
MODES: dict[str, tuple[list[str], str | None]] = {
    "release": (RELEASE_FLAGS, None),
    "asan": (
        ["-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer", "-g", "-O1"],
        "libclang_rt.asan_osx_dynamic.dylib",
    ),
    "tsan": (
        ["-fsanitize=thread", "-fno-omit-frame-pointer", "-g", "-O1"],
        "libclang_rt.tsan_osx_dynamic.dylib",
    ),
}
# Absolute paths: a relative -I is resolved against the working directory, so a run started
# outside the repository root fails every header.
INCLUDE_FLAGS: list[str] = [f"-I{os.path.join(REPO, 'include')}", f"-I{os.path.join(REPO, 'src', 'lib')}"]
TEST_INCLUDE_FLAGS: list[str] = [
    *INCLUDE_FLAGS,
    f"-I{os.path.join(REPO, 'tests', 'Unit_Tests')}",
    f"-I{os.path.join(REPO, 'tests', 'test_data')}",
]
OBJC_FLAGS: list[str] = ["-x", "objective-c++", "-fobjc-arc", "-fobjc-exceptions"]
FRAMEWORK_FLAGS: list[str] = ["-framework", "Accelerate", "-framework", "Foundation", "-lpthread"]
XCTEST_FLAGS: list[str] = ["-framework", "XCTest"]


def xcrun(*args: str) -> str:
    """Return the stdout of an xcrun invocation, without its trailing newline."""
    return subprocess.run(
        ["xcrun", *args], check=True, capture_output=True, text=True
    ).stdout.strip()


SDK: str = xcrun("--show-sdk-path")
# Compiler identity: an Xcode update at the same path changes what -Werror and the analyzer accept,
# so every stamp that caches compiler output includes it.
TOOLCHAIN: str = xcrun("clang++", "--version")
# xcrun strips DYLD_* variables, so the test host is called directly (needed for the ASan runtime).
XCTEST_HOST: str = xcrun("-f", "xctest")
PLATFORM_FRAMEWORKS: str = os.path.join(
    xcrun("--sdk", "macosx", "--show-sdk-platform-path"), "Developer", "Library", "Frameworks"
)


def mode_flags(mode: str) -> list[str]:
    """Return the optimisation and sanitizer flags of a build mode."""
    return MODES[mode][0]


def sanitizer_runtime(mode: str) -> str | None:
    """Return the sanitizer runtime library that a mode needs, or None when it needs none."""
    name = MODES[mode][1]
    if name is None:
        return None
    return xcrun("clang++", f"-print-file-name=lib/darwin/{name}")


def write_stamp(path: str, text: str) -> bool:
    """Write a stamp or generated file only when its content changes. Return True if it was written."""
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            if f.read() == text:
                return False
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return True


def stamp_differs(path: str, text: str) -> bool:
    """Return True when a stamp is missing or holds other text. Writes nothing."""
    if not os.path.exists(path):
        return True
    with open(path, encoding="utf-8") as f:
        return f.read() != text


def touch_stamp(path: str) -> None:
    """Write a pass stamp always, so its time is the time of the last pass even when its text is unchanged."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write("passed\n")


def dependency_inputs(dep_path: str) -> list[str]:
    """Return the files listed in a make-style dependency file written by -MMD -MF."""
    with open(dep_path, encoding="utf-8") as f:
        text = f.read().replace("\\\n", " ").replace("\\ ", "\x00")
    parts = text.split()
    return [p.replace("\x00", " ") for p in parts[1:]]


def is_stale(obj: str, src: str, dep: str, force: bool) -> bool:
    """Return True when an object must be compiled again."""
    if force or not os.path.exists(obj) or not os.path.exists(dep):
        return True
    obj_time = os.path.getmtime(obj)
    inputs = [src] + dependency_inputs(dep)
    return any(not os.path.exists(p) or os.path.getmtime(p) > obj_time for p in inputs)


def compile_object(src: str, obj: str, dep: str, flags: Sequence[str]) -> str | None:
    """Compile one source file. Return None on success, or the compiler's error text."""
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    result = subprocess.run(
        ["xcrun", "clang++", *flags, "-MMD", "-MF", dep, "-c", src, "-o", obj],
        check=False, capture_output=True, text=True,
    )
    if result.returncode != 0:
        return result.stderr or result.stdout
    return None


def run_parallel(function: Callable[[T], R], items: Sequence[T]) -> list[R]:
    """Apply a function to every item on one thread per CPU and return the results in order."""
    if not items:
        return []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        return list(pool.map(function, items))


def newer_than(path: str, reference: str) -> bool:
    """Return True when the file is newer than the reference, or the reference is missing."""
    if not os.path.exists(reference):
        return True
    return os.path.exists(path) and os.path.getmtime(path) > os.path.getmtime(reference)


def link_program(output: str, inputs: Sequence[str], extra_flags: Sequence[str]) -> str | None:
    """Link a program or bundle. Return None on success, or the linker's error text."""
    os.makedirs(os.path.dirname(output), exist_ok=True)
    result = subprocess.run(
        ["xcrun", "clang++", *extra_flags, "-o", output, *inputs],
        check=False, capture_output=True, text=True,
    )
    if result.returncode != 0:
        return result.stderr or result.stdout
    return None


def find_sources(folder: str, suffixes: tuple[str, ...]) -> list[str]:
    """Return the sorted repository-relative paths of the files under a folder with one of the suffixes."""
    found: list[str] = []
    base = os.path.join(REPO, folder)
    for root, _dirs, files in os.walk(base):
        for name in files:
            if name.endswith(suffixes):
                found.append(os.path.relpath(os.path.join(root, name), REPO))
    return sorted(found)
