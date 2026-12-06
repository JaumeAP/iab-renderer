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

import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WARNING_FLAGS = [
    "-Wall", "-Wextra", "-Wshadow", "-Wconversion", "-Wsign-conversion", "-Werror",
]
LANGUAGE_FLAGS = ["-std=c++17", "-arch", "arm64", "-mcpu=native"]
RELEASE_FLAGS = ["-O2"]
SANITIZE_FLAGS = [
    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
    "-fno-omit-frame-pointer", "-g", "-O1",
]
INCLUDE_FLAGS = ["-Iinclude", "-Isrc/lib"]
TEST_INCLUDE_FLAGS = ["-Iinclude", "-Isrc/lib", "-Itests/Unit_Tests", "-Itests/test_data"]
OBJC_FLAGS = ["-x", "objective-c++", "-fobjc-arc", "-fobjc-exceptions"]
FRAMEWORK_FLAGS = ["-framework", "Accelerate", "-framework", "Foundation", "-lpthread"]
XCTEST_FLAGS = ["-framework", "XCTest"]


def xcrun(*args):
    """Return the stdout of an xcrun invocation, without its trailing newline."""
    return subprocess.run(
        ["xcrun", *args], check=True, capture_output=True, text=True
    ).stdout.strip()


SDK = xcrun("--show-sdk-path")
# xcrun strips DYLD_* variables, so the test host is called directly (needed for the ASan runtime).
XCTEST_HOST = xcrun("-f", "xctest")
PLATFORM_FRAMEWORKS = os.path.join(
    xcrun("--sdk", "macosx", "--show-sdk-platform-path"), "Developer", "Library", "Frameworks"
)


def mode_flags(sanitize):
    """Return the optimisation and sanitizer flags of a build mode."""
    return SANITIZE_FLAGS if sanitize else RELEASE_FLAGS


def mode_name(sanitize):
    """Return the name of the build mode, which is also its folder in the scratch directory."""
    return "sanitize" if sanitize else "release"


def write_stamp(path, text):
    """Write a stamp or generated file only when its content changes. Return True if it was written."""
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            if f.read() == text:
                return False
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return True


def dependency_inputs(dep_path):
    """Return the files listed in a make-style dependency file written by -MMD -MF."""
    with open(dep_path, encoding="utf-8") as f:
        text = f.read().replace("\\\n", " ").replace("\\ ", "\x00")
    parts = text.split()
    return [p.replace("\x00", " ") for p in parts[1:]]


def is_stale(obj, src, dep, force):
    """Return True when an object must be compiled again."""
    if force or not os.path.exists(obj) or not os.path.exists(dep):
        return True
    obj_time = os.path.getmtime(obj)
    inputs = [src] + dependency_inputs(dep)
    return any(not os.path.exists(p) or os.path.getmtime(p) > obj_time for p in inputs)


def compile_object(src, obj, dep, flags):
    """Compile one source file. Return None on success, or the compiler's error text."""
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    result = subprocess.run(
        ["xcrun", "clang++", *flags, "-MMD", "-MF", dep, "-c", src, "-o", obj],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        return result.stderr or result.stdout
    return None


def run_parallel(function, items):
    """Apply a function to every item on one thread per CPU and return the results in order."""
    if not items:
        return []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        return list(pool.map(function, items))


def newer_than(path, reference):
    """Return True when the file is newer than the reference, or the reference is missing."""
    if not os.path.exists(reference):
        return True
    return os.path.exists(path) and os.path.getmtime(path) > os.path.getmtime(reference)


def link_program(output, inputs, extra_flags):
    """Link a program or bundle. Return None on success, or the linker's error text."""
    os.makedirs(os.path.dirname(output), exist_ok=True)
    result = subprocess.run(
        ["xcrun", "clang++", *extra_flags, "-o", output, *inputs],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        return result.stderr or result.stdout
    return None


def find_sources(folder, suffixes):
    """Return the sorted repository-relative paths of the files under a folder with one of the suffixes."""
    found = []
    base = os.path.join(REPO, folder)
    for root, _dirs, files in os.walk(base):
        for name in files:
            if name.endswith(suffixes):
                found.append(os.path.relpath(os.path.join(root, name), REPO))
    return sorted(found)
