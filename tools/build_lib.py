#!/usr/bin/env python3
"""Incremental build of the library (src/lib) into <scratch>/<mode>/lib.

Usage: build_lib.py <scratch-dir> [--sanitize]

Prints how many objects were compiled and whether the archive was relinked.
Other tools import build_library() to get the object list.
"""

import argparse
import os
import subprocess
import sys

import incremental as inc


def build_library(scratch, sanitize=False):
    """Bring the library objects and archive up to date. Return the object paths; exit on a compile error."""
    outdir = os.path.join(scratch, inc.mode_name(sanitize), "lib")
    flags = [
        *inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.mode_flags(sanitize),
        *inc.INCLUDE_FLAGS, *inc.WARNING_FLAGS,
    ]
    force = inc.write_stamp(os.path.join(outdir, "flags.txt"), " ".join(flags) + "\n")

    sources = inc.find_sources("src/lib", (".cpp", ".mm"))
    jobs = []
    for src in sources:
        obj = os.path.join(outdir, "obj", src + ".o")
        dep = obj + ".d"
        jobs.append((src, obj, dep, inc.is_stale(obj, os.path.join(inc.REPO, src), dep, force)))

    def work(job):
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

    objects = [obj for _src, obj, _dep, _stale in jobs]
    archive = os.path.join(outdir, "libIABLib.a")
    relink = bool(results) or any(inc.newer_than(obj, archive) for obj in objects)
    if relink:
        os.makedirs(outdir, exist_ok=True)
        subprocess.run(
            ["xcrun", "libtool", "-static", "-no_warning_for_no_symbols", "-o", archive, *objects],
            check=True,
        )
    print(
        f"library ({inc.mode_name(sanitize)}): {len(sources)} sources, "
        f"compiled {len(results)}, up to date {len(sources) - len(results)}, "
        f"archive {'relinked' if relink else 'up to date'}"
    )
    return objects


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    parser.add_argument("--sanitize", action="store_true", help="ASan and UBSan build")
    args = parser.parse_args(argv)
    build_library(os.path.abspath(args.scratch), args.sanitize)


if __name__ == "__main__":
    main(sys.argv[1:])
