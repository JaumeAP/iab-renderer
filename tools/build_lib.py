#!/usr/bin/env python3
"""Incremental build of the library (src/lib) into <scratch>/<mode>/lib.

Usage: build_lib.py <scratch-dir> [--mode {release,asan,tsan}]

Prints how many objects were compiled and whether the archive was relinked.
Other tools import build_library() to get the object list.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys

import incremental as inc


def build_library(scratch: str, mode: str = "release") -> list[str]:
    """Bring the library objects and archive up to date. Return the object paths; exit on a compile error."""
    outdir = os.path.join(scratch, mode, "lib")
    flags = [
        *inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.mode_flags(mode),
        *inc.INCLUDE_FLAGS, *inc.WARNING_FLAGS,
    ]
    # The flags stamp is written only after every object compiled: a failed run
    # must not leave old objects looking current under the new flags.
    flags_text = " ".join(flags) + "\n" + inc.TOOLCHAIN + "\n"
    flags_path = os.path.join(outdir, "flags.txt")
    force = inc.stamp_differs(flags_path, flags_text)

    sources = inc.find_sources("src/lib", (".cpp", ".mm"))
    jobs: list[tuple[str, str, str, bool]] = []
    for src in sources:
        obj = os.path.join(outdir, "obj", src + ".o")
        dep = obj + ".d"
        jobs.append((src, obj, dep, inc.is_stale(obj, os.path.join(inc.REPO, src), dep, force)))

    def work(job: tuple[str, str, str, bool]) -> tuple[str, str | None] | None:
        src, obj, dep, stale = job
        if not stale:
            return None
        error = inc.compile_object(os.path.join(inc.REPO, src), obj, dep, flags)
        return (src, error)

    results = [r for r in inc.run_parallel(work, jobs) if r is not None]
    for src, error in results:
        if error:
            sys.stderr.write(f"compile failed: {src}\n{error}\n")
    if any(error for _src, error in results):
        sys.exit(1)
    inc.write_stamp(flags_path, flags_text)

    objects = [obj for _src, obj, _dep, _stale in jobs]
    archive = os.path.join(outdir, "libIABLib.a")
    # The member list is stamped, so a removed source drops out of the archive. The stamp is
    # written after libtool succeeds, so a failed link is retried on the next run.
    members_text = "".join(obj + "\n" for obj in objects)
    members_path = os.path.join(outdir, "members.txt")
    members_changed = inc.stamp_differs(members_path, members_text)
    relink = bool(results) or members_changed or any(inc.newer_than(obj, archive) for obj in objects)
    if relink:
        os.makedirs(outdir, exist_ok=True)
        subprocess.run(
            ["xcrun", "libtool", "-static", "-no_warning_for_no_symbols", "-o", archive, *objects],
            check=True,
        )
        inc.write_stamp(members_path, members_text)
    print(
        f"library ({mode}): {len(sources)} sources, "
        f"compiled {len(results)}, up to date {len(sources) - len(results)}, "
        f"archive {'relinked' if relink else 'up to date'}"
    )
    return objects


def main(argv: list[str]) -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    parser.add_argument("--mode", choices=sorted(inc.MODES), default="release", help="build mode")
    args = parser.parse_args(argv)
    build_library(os.path.abspath(args.scratch), args.mode)


if __name__ == "__main__":
    main(sys.argv[1:])
