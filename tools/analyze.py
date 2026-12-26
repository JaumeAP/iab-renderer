#!/usr/bin/env python3
"""Static analysis of the library with the clang static analyzer (clang++ --analyze).

Usage: analyze.py <scratch-dir>

Every library source is analysed with the analyzer's default checker set. Any
finding or analyzer error fails the run. A source is analysed again only when it,
or a header in its release dependency file, is newer than its result file.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys

import incremental as inc


def analyze_one(job: tuple[str, str, list[str], str, bool]) -> tuple[str, str | None]:
    """Analyse one source, or reuse its result when nothing it depends on changed. Return (src, findings text or None)."""
    src, result, flags, dep, force = job
    if os.path.exists(result) and not inc.is_stale(result, os.path.join(inc.REPO, src), dep, force):
        with open(result, encoding="utf-8") as f:
            text = f.read()
        return src, text or None

    run = subprocess.run(
        ["xcrun", "clang++", *flags, "--analyze", "-Xanalyzer", "-analyzer-output=text",
         "-o", os.devnull, os.path.join(inc.REPO, src)],
        check=False, capture_output=True, text=True,
    )
    text = run.stdout + run.stderr
    findings = run.returncode != 0 or "warning:" in text or "error:" in text
    os.makedirs(os.path.dirname(result), exist_ok=True)
    with open(result, "w", encoding="utf-8") as f:
        f.write(text if findings else "")
    return src, text if findings else None


def main(argv: list[str]) -> None:
    parser = argparse.ArgumentParser(description=(__doc__ or "").split("\n")[0])
    parser.add_argument("scratch", help="scratch directory for all build outputs")
    args = parser.parse_args(argv)
    scratch = os.path.abspath(args.scratch)

    # USE_MAC_ACCELERATE: the code of the default macOS build (CMake option IAB_RENDERER_ACCELERATE).
    flags = [*inc.LANGUAGE_FLAGS, "-isysroot", inc.SDK, *inc.INCLUDE_FLAGS, *inc.WARNING_FLAGS,
             "-DUSE_MAC_ACCELERATE"]
    # Results are reused only under the same flags and compiler; a change re-analyses every source.
    stamp = os.path.join(scratch, "analyze", "flags.txt")
    flags_text = " ".join(flags) + "\n" + inc.TOOLCHAIN + "\n"
    force = inc.stamp_differs(stamp, flags_text)
    sources = inc.find_sources("src/lib", (".cpp", ".mm"))
    jobs: list[tuple[str, str, list[str], str, bool]] = []
    for src in sources:
        dep = os.path.join(scratch, "release", "lib", "obj", src + ".o.d")
        result = os.path.join(scratch, "analyze", src + ".txt")
        jobs.append((src, result, flags, dep, force))

    outcomes = inc.run_parallel(analyze_one, jobs)
    inc.write_stamp(stamp, flags_text)
    bad = [(src, text) for src, text in outcomes if text is not None]
    print(f"analyze: {len(sources)} sources, findings in {len(bad)}")
    for src, text in bad:
        sys.stderr.write(f"\n--- {src} ---\n{text[-3000:]}\n")
    if bad:
        sys.exit("static analysis failed: " + " ".join(src for src, _text in bad))


if __name__ == "__main__":
    main(sys.argv[1:])
