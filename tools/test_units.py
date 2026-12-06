#!/usr/bin/env python3
"""Incremental XCTest runner for tests/Unit_Tests and the GoogleTest bundle.

Usage: test_units.py <scratch-dir> [--mode {release,asan,tsan}] [--all] [--only PATH ...]

Each test source (*.mm) is built into its own XCTest bundle, linked with only the
library objects its undefined symbols reach. The GoogleTest sources (*.cpp, *.mm under
tests/GoogleTest_Unit_Tests) build with the XCTest shim of their gtest_xctest folder into
one bundle. A bundle is run only when its test objects, one of its library objects or its
link changed since its last pass, unless --all is given. A selector that matches no test
source is an error.
"""

from __future__ import annotations

import argparse
import os
import plistlib
import re
import subprocess
import sys
from typing import NamedTuple

import incremental as inc
from build_lib import build_library

EXECUTED = re.compile(r"Executed (\d+) tests?, with (\d+) failures? \((\d+) unexpected\)")
# A sanitizer report fails the bundle even when XCTest reports every test as passed.
SANITIZER_REPORT = re.compile(r"ThreadSanitizer:|AddressSanitizer:|runtime error:")
UNIT_ROOT = "tests/Unit_Tests"
GTEST_ROOT = "tests/GoogleTest_Unit_Tests"
# The GoogleTest sources build with the XCTest shim of this folder into one bundle.
GTEST_SHIM = os.path.join(GTEST_ROOT, "gtest_xctest")
GTEST_LABEL = "GoogleTest"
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
    test_objs: list[str],
    lib_objects: list[str],
    lib_defined: dict[str, set[str]],
    lib_undefined: dict[str, set[str]],
) -> list[str]:
    """Return the library objects that the test objects reach through undefined symbols."""
    owner: dict[str, str] = {}
    for obj in lib_objects:
        for sym in lib_defined[obj]:
            owner.setdefault(sym, obj)
    needed: set[str] = set()
    seen: set[str] = set()
    queue = [sym for obj in test_objs for sym in symbol_list("-uj", obj)]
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


def unit_sources(only: list[str] | None) -> list[str]:
    """Return the Unit_Tests sources to run, after the --only filter and the known gaps."""
    sources = inc.find_sources(UNIT_ROOT, (".mm",))
    if not sources:
        sys.exit(f"error: no test source under {UNIT_ROOT}")
    if only:
        sources = [s for s in sources if any(p in s for p in only)]
    runnable = [s for s in sources if s not in KNOWN_GAPS]
    if only and not runnable and not gtest_selected(only):
        sys.exit(f"error: --only matched no runnable test source: {' '.join(only)}")
    return runnable


def gtest_selected(only: list[str] | None) -> bool:
    """Return True when the GoogleTest bundle runs: always, unless --only names none of its paths."""
    if not only:
        return True
    return any(p in GTEST_LABEL or any(p in s for s in gtest_sources()) for p in only)


def gtest_sources() -> list[str]:
    """Return the GoogleTest sources that make up the one GoogleTest bundle."""
    return inc.find_sources(GTEST_ROOT, (".cpp", ".mm"))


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


def run_bundle(bundle: str, env: dict[str, str] | None, cwd: str) -> tuple[int, int, bool, str]:
    """Run one XCTest bundle directory with xctest. Return (passed, failed, ok, output).

    The run starts in cwd, a scratch folder: the tests write their files into the working
    directory (the CheckParameters tests write .bin files). A bundle that executes no test
    fails: a gate must not pass on an empty run.
    """
    try:
        result = subprocess.run(
            [inc.XCTEST_HOST, bundle], check=False, capture_output=True, text=True, env=env,
            timeout=BUNDLE_TIMEOUT_SECONDS, cwd=cwd,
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


def compile_flags(mode: str, *, objc: bool, includes: tuple[str, ...] = ()) -> list[str]:
    """Return the compile flags of a test source: Objective-C++ when objc, otherwise C++."""
    flags = [
        *inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.mode_flags(mode),
        *inc.TEST_INCLUDE_FLAGS, *(f"-I{path}" for path in includes), *inc.WARNING_FLAGS,
    ]
    if objc:
        return [*flags, *inc.OBJC_FLAGS, "-F", inc.PLATFORM_FRAMEWORKS]
    return flags


def compile_source(src: str, obj: str, flags: list[str], force: bool) -> None:
    """Compile one test source when it, a header it includes, or the flags changed. Exit on a compile error."""
    dep = obj + ".d"
    if inc.is_stale(obj, os.path.join(inc.REPO, src), dep, force):
        error = inc.compile_object(os.path.join(inc.REPO, src), obj, dep, flags)
        if error:
            sys.stderr.write(f"compile failed: {src}\n{error}\n")
            sys.exit(1)


# The library objects, each with its defined and undefined symbols (nm -gUj, nm -uj).
LibraryGraph = tuple[list[str], dict[str, set[str]], dict[str, set[str]]]


class Bundle(NamedTuple):
    """One XCTest bundle: its label, executable name, directory, linked objects and stamps."""

    label: str
    name: str
    path: str
    objects: list[str]
    passed_stamp: str
    objects_stamp: str

    @property
    def binary(self) -> str:
        """Return the executable inside the bundle."""
        return os.path.join(self.path, "Contents", "MacOS", self.name)


def make_bundle(label: str, test_root: str, test_objs: list[str], lib: LibraryGraph) -> Bundle:
    """Return the bundle of the test objects, with the library objects they reach."""
    lib_objects, lib_defined, lib_undefined = lib
    return Bundle(
        label=label,
        name=os.path.splitext(os.path.basename(label))[0],
        path=os.path.join(test_root, label + ".xctest"),
        objects=[*test_objs, *closure(test_objs, lib_objects, lib_defined, lib_undefined)],
        passed_stamp=os.path.join(test_root, "passed", label + ".stamp"),
        objects_stamp=os.path.join(test_root, "linked", label + ".objects"),
    )


def link_bundle(spec: Bundle, force: bool, link_flags: list[str]) -> bool:
    """Write the bundle's Info.plist and link its executable when needed. Return True when it was linked.

    The object list is stamped only after a successful link, so a failed link is retried.
    """
    plist = plistlib.dumps({
        "CFBundleExecutable": spec.name,
        "CFBundleIdentifier": "org.iab-renderer.tests." + spec.name,
        "CFBundlePackageType": "BNDL",
        "CFBundleName": spec.name,
    }).decode("utf-8")
    plist_changed = inc.write_stamp(os.path.join(spec.path, "Contents", "Info.plist"), plist)
    objects_text = "\n".join(sorted(spec.objects)) + "\n"
    objects_changed = inc.stamp_differs(spec.objects_stamp, objects_text)
    binary = spec.binary
    linked = force or plist_changed or objects_changed or not os.path.exists(binary) or any(
        inc.newer_than(obj, binary) for obj in spec.objects
    )
    if linked:
        error = inc.link_program(binary, spec.objects, link_flags)
        if error:
            sys.stderr.write(f"link failed: {spec.label}\n{error}\n")
            sys.exit(1)
        inc.write_stamp(spec.objects_stamp, objects_text)
    return linked


def main(argv: list[str]) -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    parser.add_argument("--mode", choices=sorted(inc.MODES), default="release", help="build mode")
    parser.add_argument("--all", action="store_true", help="run every bundle, not only the stale ones")
    parser.add_argument("--only", nargs="+", metavar="PATH", help="test sources whose path contains one of these")
    args = parser.parse_args(argv)

    scratch = os.path.abspath(args.scratch)
    mode = args.mode
    link_flags = [
        "-bundle", *inc.LANGUAGE_FLAGS, *inc.mode_flags(mode),
        *inc.FRAMEWORK_FLAGS, *inc.XCTEST_FLAGS, "-F", inc.PLATFORM_FRAMEWORKS,
    ]
    test_root = os.path.join(scratch, mode, "tests")
    unit_flags = compile_flags(mode, objc=True)
    # Compile and link flags both go in the stamp; a change forces recompile and relink.
    # Written after the last compile succeeds (see build_lib.py)
    shim = os.path.join(inc.REPO, GTEST_SHIM)
    flags_text = (
        " ".join(unit_flags) + "\nlink: " + " ".join(link_flags)
        + "\ngtest: " + " ".join(compile_flags(mode, objc=True, includes=(shim,)))
        + "\n" + inc.TOOLCHAIN + "\n"
    )
    flags_path = os.path.join(test_root, "flags.txt")
    force = inc.stamp_differs(flags_path, flags_text)

    lib_objects = build_library(scratch, mode)
    lib_defined = {obj: symbol_list("-gUj", obj) for obj in lib_objects}
    lib_undefined = {obj: symbol_list("-uj", obj) for obj in lib_objects}
    lib = (lib_objects, lib_defined, lib_undefined)

    run_env = sanitizer_environment(mode) if inc.MODES[mode][1] else None
    sources = unit_sources(args.only)
    with_gtest = gtest_selected(args.only)
    gaps = [s for s in KNOWN_GAPS if s in inc.find_sources(UNIT_ROOT, (".mm",))]
    failures: list[str] = []
    passed_tests = failed_tests = bundles_run = bundles_up_to_date = 0

    specs: list[Bundle] = []
    for src in sources:
        obj = os.path.join(test_root, "obj", src + ".o")
        compile_source(src, obj, unit_flags, force)
        specs.append(make_bundle(src, test_root, [obj], lib))

    if with_gtest:
        gtest_objs = []
        for src in gtest_sources():
            obj = os.path.join(test_root, "gtest", "obj", src + ".o")
            compile_source(src, obj, compile_flags(mode, objc=src.endswith(".mm"), includes=(shim,)), force)
            gtest_objs.append(obj)
        specs.append(make_bundle(GTEST_LABEL, test_root, gtest_objs, lib))

    run_dir = os.path.join(test_root, "run")
    os.makedirs(run_dir, exist_ok=True)
    for spec in specs:
        linked = link_bundle(spec, force, link_flags)
        if not (args.all or linked or inc.newer_than(spec.binary, spec.passed_stamp)):
            bundles_up_to_date += 1
            continue

        bundles_run += 1
        passed, failed, ok, text = run_bundle(spec.path, run_env, run_dir)
        passed_tests += passed
        failed_tests += failed
        if ok:
            inc.touch_stamp(spec.passed_stamp)
        else:
            failures.append(spec.label)
            sys.stderr.write(f"\n--- {spec.label} ---\n{text[-4000:]}\n")

    # With --only the stamp is not written: the objects left out keep their old flags,
    # so the next full run must see the flags as changed and rebuild them.
    if not args.only:
        inc.write_stamp(flags_path, flags_text)
    gtest_summary = (
        f"GoogleTest sources {len(gtest_sources())} in one bundle" if with_gtest
        else "GoogleTest bundle not selected (--only)"
    )
    print(
        f"unit tests ({mode}): {len(sources)} sources, run {bundles_run}, up to date {bundles_up_to_date}; "
        f"passed {passed_tests}, failed {failed_tests}, {gtest_summary}, "
        f"not implemented {len(gaps)} Unit_Tests sources"
    )
    for src in gaps:
        print(f"not implemented: {src}: {KNOWN_GAPS[src]}")
    if failures:
        sys.exit(f"failed bundles: {' '.join(failures)}")


if __name__ == "__main__":
    main(sys.argv[1:])
