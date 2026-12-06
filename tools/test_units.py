#!/usr/bin/env python3
"""Incremental XCTest runner for tests/Unit_Tests.

Usage: test_units.py <scratch-dir> [--sanitize] [--all] [--only PATH ...]

Each test source (*.mm) is built into its own XCTest bundle, linked with only the
library objects its undefined symbols reach. A bundle is run only when its test
object, one of its library objects or its link changed since its last pass, unless
--all is given. A selector that matches no test source is an error.

The GoogleTest sources (tests/GoogleTest_Unit_Tests) are not built here yet; they
are counted as not implemented.
"""

import argparse
import os
import plistlib
import re
import subprocess
import sys

import incremental as inc
from build_lib import build_library

EXECUTED = re.compile(r"Executed (\d+) tests?, with (\d+) failures? \((\d+) unexpected\)")
UNIT_ROOT = "tests/Unit_Tests"
GTEST_ROOT = "tests/GoogleTest_Unit_Tests"
# Known gaps: sources that cannot be built from this repository. Reported as not
# implemented, never as passed.
KNOWN_GAPS = {
    "tests/Unit_Tests/binaural/HrirSet_Test.mm": "includes hrir_set.h, which is not in this repository",
}


def symbol_list(flag, obj):
    """Return the names of the external symbols selected by an nm flag, such as -gUj or -uj."""
    out = subprocess.run(["xcrun", "nm", flag, obj], capture_output=True, text=True, check=True)
    return {line.strip() for line in out.stdout.splitlines() if line.strip()}


def closure(test_obj, lib_objects, lib_defined, lib_undefined):
    """Return the library objects that the test object reaches through undefined symbols."""
    owner = {}
    for obj in lib_objects:
        for sym in lib_defined[obj]:
            owner.setdefault(sym, obj)
    needed, seen = set(), set()
    queue = list(symbol_list("-uj", test_obj))
    while queue:
        sym = queue.pop()
        if sym in seen:
            continue
        seen.add(sym)
        obj = owner.get(sym)
        if obj is None or obj in needed:
            continue
        needed.add(obj)
        queue.extend(lib_undefined[obj])
    return [obj for obj in lib_objects if obj in needed]


def selected_sources(only):
    """Return the test sources to run, after the --only filter."""
    sources = inc.find_sources(UNIT_ROOT, (".mm",))
    if not sources:
        sys.exit(f"error: no test source under {UNIT_ROOT}")
    if only:
        sources = [s for s in sources if any(p in s for p in only)]
        if not sources:
            sys.exit(f"error: --only matched no test source: {' '.join(only)}")
    return [s for s in sources if s not in KNOWN_GAPS]


def sanitizer_environment():
    """Return the environment for an ASan run: the xctest host is not instrumented, so the ASan runtime is injected.

    Leak detection is off: it needs developer mode on this Mac and is not a required check.
    """
    runtime = subprocess.run(
        ["xcrun", "clang++", "-print-file-name=lib/darwin/libclang_rt.asan_osx_dynamic.dylib"],
        capture_output=True, text=True, check=True,
    ).stdout.strip()
    env = dict(os.environ)
    env["DYLD_INSERT_LIBRARIES"] = runtime
    env["ASAN_OPTIONS"] = "detect_leaks=0:halt_on_error=1"
    env["UBSAN_OPTIONS"] = "halt_on_error=1:print_stacktrace=1"
    return env


def run_bundle(bundle, env):
    """Run one XCTest bundle directory with xctest. Return (passed, failed, ok, output)."""
    result = subprocess.run([inc.XCTEST_HOST, bundle], capture_output=True, text=True, env=env)
    text = result.stdout + result.stderr
    found = EXECUTED.findall(text)
    if not found:
        return 0, 0, False, text
    executed, failed, _unexpected = (int(v) for v in found[-1])
    return executed - failed, failed, result.returncode == 0 and failed == 0, text


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    parser.add_argument("--sanitize", action="store_true", help="ASan and UBSan build and run")
    parser.add_argument("--all", action="store_true", help="run every bundle, not only the stale ones")
    parser.add_argument("--only", nargs="+", metavar="PATH", help="test sources whose path contains one of these")
    args = parser.parse_args(argv)

    scratch = os.path.abspath(args.scratch)
    mode = inc.mode_name(args.sanitize)
    flags = [
        *inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.mode_flags(args.sanitize),
        *inc.TEST_INCLUDE_FLAGS, *inc.WARNING_FLAGS, *inc.OBJC_FLAGS,
        "-F", inc.PLATFORM_FRAMEWORKS,
    ]
    link_flags = [
        "-bundle", *inc.LANGUAGE_FLAGS, *inc.mode_flags(args.sanitize),
        *inc.FRAMEWORK_FLAGS, *inc.XCTEST_FLAGS, "-F", inc.PLATFORM_FRAMEWORKS,
    ]
    test_root = os.path.join(scratch, mode, "tests")
    force = inc.write_stamp(os.path.join(test_root, "flags.txt"), " ".join(flags) + "\n")

    lib_objects = build_library(scratch, args.sanitize)
    lib_defined = {obj: symbol_list("-gUj", obj) for obj in lib_objects}
    lib_undefined = {obj: symbol_list("-uj", obj) for obj in lib_objects}

    run_env = sanitizer_environment() if args.sanitize else None
    sources = selected_sources(args.only)
    gaps =[s for s in KNOWN_GAPS if s in inc.find_sources(UNIT_ROOT, (".mm",))]
    failures = []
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
        linked = plist_changed or not os.path.exists(binary) or any(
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
            inc.write_stamp(stamp, "passed\n")
        else:
            failures.append(src)
            sys.stderr.write(f"\n--- {src} ---\n{text[-4000:]}\n")

    print(
        f"unit tests ({mode}): {len(sources)} sources, run {bundles_run}, up to date {bundles_up_to_date}; "
        f"passed {passed_tests}, failed {failed_tests}, expected failures 0, skipped 0, "
        f"not implemented {len(inc.find_sources(GTEST_ROOT, ('.cpp',)))} GoogleTest sources "
        f"and {len(gaps)} Unit_Tests sources"
    )
    for src in gaps:
        print(f"not implemented: {src}: {KNOWN_GAPS[src]}")
    if failures:
        sys.exit(f"failed bundles: {' '.join(failures)}")


if __name__ == "__main__":
    main(sys.argv[1:])
