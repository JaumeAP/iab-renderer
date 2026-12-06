#!/usr/bin/env python3
"""Incremental XCTest runner for tests/Unit_Tests.

Usage: test_units.py <scratch-dir> [--mode {release,asan,tsan}] [--all] [--only PATH ...]

Each test source (*.mm) is built into its own XCTest bundle, linked with only the
library objects its undefined symbols reach. A bundle is run only when its test
object, one of its library objects or its link changed since its last pass, unless
--all is given. A selector that matches no test source is an error.

The GoogleTest sources (tests/GoogleTest_Unit_Tests) are not built here yet; they
are counted as not implemented.
"""

from __future__ import annotations

import argparse
import os
import plistlib
import re
import subprocess
import sys

import incremental as inc
from build_lib import build_library

EXECUTED = re.compile(r"Executed (\d+) tests?, with (\d+) failures? \((\d+) unexpected\)")
# A sanitizer report fails the bundle even when XCTest reports every test as passed.
SANITIZER_REPORT = re.compile(r"ThreadSanitizer:|AddressSanitizer:|runtime error:")
UNIT_ROOT = "tests/Unit_Tests"
GTEST_ROOT = "tests/GoogleTest_Unit_Tests"
# One bundle that hangs must not block the check forever.
BUNDLE_TIMEOUT_SECONDS = 600
# Known gaps: sources that cannot be built from this repository. Reported as not
# implemented, never as passed.
KNOWN_GAPS = {
    "tests/Unit_Tests/binaural/HrirSet_Test.mm": "includes hrir_set.h, which is not in this repository",
}


def symbol_list(flag: str, obj: str) -> set[str]:
    """Return the names of the external symbols selected by an nm flag, such as -gUj or -uj."""
    out = subprocess.run(["xcrun", "nm", flag, obj], capture_output=True, text=True, check=True)
    return {line.strip() for line in out.stdout.splitlines() if line.strip()}


def closure(
    test_obj: str,
    lib_objects: list[str],
    lib_defined: dict[str, set[str]],
    lib_undefined: dict[str, set[str]],
) -> list[str]:
    """Return the library objects that the test object reaches through undefined symbols."""
    owner: dict[str, str] = {}
    for obj in lib_objects:
        for sym in lib_defined[obj]:
            owner.setdefault(sym, obj)
    needed: set[str] = set()
    seen: set[str] = set()
    queue = list(symbol_list("-uj", test_obj))
    while queue:
        sym = queue.pop()
        if sym in seen:
            continue
        seen.add(sym)
        owner_obj = owner.get(sym)
        if owner_obj is None or owner_obj in needed:
            continue
        needed.add(owner_obj)
        queue.extend(lib_undefined[owner_obj])
    return [obj for obj in lib_objects if obj in needed]


def selected_sources(only: list[str] | None) -> list[str]:
    """Return the test sources to run, after the --only filter and the known gaps."""
    sources = inc.find_sources(UNIT_ROOT, (".mm",))
    if not sources:
        sys.exit(f"error: no test source under {UNIT_ROOT}")
    if only:
        sources = [s for s in sources if any(p in s for p in only)]
        if not sources:
            sys.exit(f"error: --only matched no test source: {' '.join(only)}")
    runnable = [s for s in sources if s not in KNOWN_GAPS]
    if only and not runnable:
        sys.exit(f"error: --only matched only known gaps, nothing to run: {' '.join(only)}")
    return runnable


def sanitizer_environment(mode: str) -> dict[str, str]:
    """Return the environment of a sanitizer run: the xctest host is not instrumented, so the runtime is injected.

    Leak detection is off: it needs developer mode on this Mac and is not a required check.
    """
    runtime = inc.sanitizer_runtime(mode)
    if runtime is None:
        raise ValueError(f"mode {mode} has no sanitizer runtime")
    env = dict(os.environ)
    env["DYLD_INSERT_LIBRARIES"] = runtime
    env["ASAN_OPTIONS"] = "detect_leaks=0:halt_on_error=1"
    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    env["TSAN_OPTIONS"] = "halt_on_error=1:second_deadlock_stack=1"
    return env


def run_bundle(bundle: str, env: dict[str, str] | None) -> tuple[int, int, bool, str]:
    """Run one XCTest bundle directory with xctest. Return (passed, failed, ok, output).

    A bundle that executes no test fails: a gate must not pass on an empty run.
    """
    try:
        result = subprocess.run(
            [inc.XCTEST_HOST, bundle], check=False, capture_output=True, text=True, env=env,
            timeout=BUNDLE_TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        return 0, 0, False, f"timed out after {BUNDLE_TIMEOUT_SECONDS} seconds: {bundle}\n"
    text = result.stdout + result.stderr
    reported = SANITIZER_REPORT.search(text) is not None
    found = EXECUTED.findall(text)
    if not found:
        return 0, 0, False, text
    executed, failed, _unexpected = (int(v) for v in found[-1])
    ok = result.returncode == 0 and failed == 0 and not reported and executed > 0
    return executed - failed, failed, ok, text


def main(argv: list[str]) -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    parser.add_argument("--mode", choices=sorted(inc.MODES), default="release", help="build mode")
    parser.add_argument("--all", action="store_true", help="run every bundle, not only the stale ones")
    parser.add_argument("--only", nargs="+", metavar="PATH", help="test sources whose path contains one of these")
    args = parser.parse_args(argv)

    scratch = os.path.abspath(args.scratch)
    mode = args.mode
    flags = [
        *inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.mode_flags(mode),
        *inc.TEST_INCLUDE_FLAGS, *inc.WARNING_FLAGS, *inc.OBJC_FLAGS,
        "-F", inc.PLATFORM_FRAMEWORKS,
    ]
    link_flags = [
        "-bundle", *inc.LANGUAGE_FLAGS, *inc.mode_flags(mode),
        *inc.FRAMEWORK_FLAGS, *inc.XCTEST_FLAGS, "-F", inc.PLATFORM_FRAMEWORKS,
    ]
    test_root = os.path.join(scratch, mode, "tests")
    # Compile and link flags both go in the stamp; a change forces recompile and relink.
    # Written after the last compile succeeds (see build_lib.py)
    flags_text = " ".join(flags) + "\nlink: " + " ".join(link_flags) + "\n" + inc.TOOLCHAIN + "\n"
    flags_path = os.path.join(test_root, "flags.txt")
    force = inc.stamp_differs(flags_path, flags_text)

    lib_objects = build_library(scratch, mode)
    lib_defined = {obj: symbol_list("-gUj", obj) for obj in lib_objects}
    lib_undefined = {obj: symbol_list("-uj", obj) for obj in lib_objects}

    run_env = sanitizer_environment(mode) if inc.MODES[mode][1] else None
    sources = selected_sources(args.only)
    gaps = [s for s in KNOWN_GAPS if s in inc.find_sources(UNIT_ROOT, (".mm",))]
    failures: list[str] = []
    passed_tests = failed_tests = bundles_run = bundles_up_to_date = 0

    for src in sources:
        name = os.path.splitext(os.path.basename(src))[0]
        test_obj = os.path.join(test_root, "obj", src + ".o")
        dep = test_obj + ".d"
        compiled = force or inc.is_stale(test_obj, os.path.join(inc.REPO, src), dep, False)
        if compiled:
            error = inc.compile_object(os.path.join(inc.REPO, src), test_obj, dep, flags)
            if error:
                sys.stderr.write(f"compile failed: {src}\n{error}\n")
                sys.exit(1)

        bundle = os.path.join(test_root, src + ".xctest")
        binary = os.path.join(bundle, "Contents", "MacOS", name)
        objects = [test_obj, *closure(test_obj, lib_objects, lib_defined, lib_undefined)]
        plist = plistlib.dumps({
            "CFBundleExecutable": name,
            "CFBundleIdentifier": "org.iab-renderer.tests." + name,
            "CFBundlePackageType": "BNDL",
            "CFBundleName": name,
        }).decode("utf-8")
        plist_changed = inc.write_stamp(os.path.join(bundle, "Contents", "Info.plist"), plist)
        linked = force or plist_changed or not os.path.exists(binary) or any(
            inc.newer_than(obj, binary) for obj in objects
        )
        if linked:
            error = inc.link_program(binary, objects, link_flags)
            if error:
                sys.stderr.write(f"link failed: {src}\n{error}\n")
                sys.exit(1)

        stamp = os.path.join(test_root, "passed", src + ".stamp")
        if not (args.all or linked or inc.newer_than(binary, stamp)):
            bundles_up_to_date += 1
            continue

        bundles_run += 1
        passed, failed, ok, text = run_bundle(bundle, run_env)
        passed_tests += passed
        failed_tests += failed
        if ok:
            inc.touch_stamp(stamp)
        else:
            failures.append(src)
            sys.stderr.write(f"\n--- {src} ---\n{text[-4000:]}\n")

    # Every object compiled (a compile failure exits before this line)
    inc.write_stamp(flags_path, flags_text)
    print(
        f"unit tests ({mode}): {len(sources)} sources, run {bundles_run}, up to date {bundles_up_to_date}; "
        f"passed {passed_tests}, failed {failed_tests}, "
        f"not implemented {len(inc.find_sources(GTEST_ROOT, ('.cpp',)))} GoogleTest sources "
        f"and {len(gaps)} Unit_Tests sources"
    )
    for src in gaps:
        print(f"not implemented: {src}: {KNOWN_GAPS[src]}")
    if failures:
        sys.exit(f"failed bundles: {' '.join(failures)}")


if __name__ == "__main__":
    main(sys.argv[1:])
