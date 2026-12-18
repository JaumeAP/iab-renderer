#!/bin/sh
# Mutation testing with Mull of the lines this branch changed, with a cache of the results.
#
# Usage: tools/mutation.sh <scratch-dir>
#
# Environment:
#   MUTATION_BASE   git ref to diff against (default origin/main). Only the lines that differ from
#                   it are mutated.
#   MUTATION_PATHS  folder whose sources are mutated (default src/lib/, the whole library).
#   MUTATION_TESTS  regular expression of the CTest tests that run on each mutant (default: all).
#   MUTATION_JOBS   parallel mutant runs (default: the number of CPUs).
#   MUTATION_ALLOW_EMPTY=1  accept a run in which no mutant was run (default: that exits 1).
#   LLVM_DIR        LLVM 18 with clang and libLLVM.dylib, built with RTTI, which Mull needs
#                   (default ~/.local/opt/llvm-18.1.8-dylib).
#   LIBCXX_DIR      libc++ 18 headers (default ~/.local/opt/libcxx-18.1.8).
#   MULL_PLUGIN     the Mull 0.39.2 compiler plugin for LLVM 18
#                   (default ~/.local/opt/mull-0.39.2/lib/mull-ir-frontend-18).
#
# The build and the cache stay in <scratch-dir>. A second run with unchanged code and tests takes
# the results from the cache; a changed line gets new mutants, and a changed test program runs the
# mutants it did not kill before. It prints one progress line every 10 seconds.
#
# Exit status: 0 when every mutant of the changed lines is killed (or no line changed), 1 when one
# survives, no mutant ran or a step fails, 2 on a usage error, 127 when a tool is missing (the gate
# reports "not run"). Untracked new sources are listed but Mull mutates only lines git sees as changed,
# so add a new file with git add first.

set -eu

if [ $# -ne 1 ]; then
    echo "usage: tools/mutation.sh <scratch-dir>" >&2
    exit 2
fi
mkdir -p "$1"
scratch=$(cd "$1" && pwd)
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"

base=${MUTATION_BASE:-origin/main}
paths=${MUTATION_PATHS:-src/lib/}
tests=${MUTATION_TESTS:-.}
llvm=${LLVM_DIR:-$HOME/.local/opt/llvm-18.1.8-dylib}
libcxx=${LIBCXX_DIR:-$HOME/.local/opt/libcxx-18.1.8}
plugin=${MULL_PLUGIN:-$HOME/.local/opt/mull-0.39.2/lib/mull-ir-frontend-18}
jobs=${MUTATION_JOBS:-$(sysctl -n hw.ncpu)}
build=$scratch/mull-build
work=$scratch/mull-work
started=$(date +%s)

say() {
    printf '[%4ds] %s\n' $(($(date +%s) - started)) "$*"
}

missing() {
    echo "not run: mutation: $1 is missing (see the comment at the top of tools/mutation.sh)" >&2
    exit 127
}

[ -x "$llvm/bin/clang++" ] || missing "$llvm/bin/clang++"
[ -f "$llvm/lib/libLLVM.dylib" ] || missing "$llvm/lib/libLLVM.dylib"
[ -d "$libcxx/include/c++/v1" ] || missing "$libcxx/include/c++/v1"
[ -f "$plugin" ] || missing "$plugin"
command -v mull-runner >/dev/null 2>&1 || missing mull-runner
command -v cmake >/dev/null 2>&1 || missing cmake
command -v ninja >/dev/null 2>&1 || missing ninja

mkdir -p "$work"
export LIBCXX_DIR="$libcxx"
# Compiled without the Mull plugin by tools/mutation/launcher.sh, so it gets no mutants.
unmutated=VectDSPMacAccelerate.cpp
export MUTATION_UNMUTATED="$unmutated"

git rev-parse --verify --quiet "$base^{commit}" >/dev/null || {
    echo "mutation: MUTATION_BASE=$base is not a commit of this repository" >&2
    exit 1
}

# The lines to mutate: what differs from the base, in the mutation paths.
changed=$({ git diff --name-only "$base" -- "$paths"; git ls-files --others --exclude-standard -- "$paths"; } |
    sort -u | grep -E '\.(cpp|h|hpp)$' || true)
if [ -z "$changed" ]; then
    say "no source line under $paths differs from $base: nothing to mutate"
    exit 0
fi
say "changed sources against $base: $(printf '%s\n' "$changed" | wc -l | tr -d ' ')"
if printf '%s\n' "$changed" | grep -q "/$unmutated\$"; then
    echo "mutation: warning: $unmutated changed and is not mutated (Apple clang compiles it)" >&2
fi

# Mull reads its configuration while the sources compile, so a change of the diff needs the changed
# files compiled again, together with those that left the diff.
tooling=$(shasum "$root/tools/mutation/launcher.sh" "$root/tools/mutation/mull-compat.h" "$plugin" | shasum | cut -d' ' -f1)
stamp="$base $paths $plugin $llvm $libcxx $unmutated $root $tooling $(git rev-parse "$base") $(git diff "$base" -- "$paths" | shasum | cut -d' ' -f1)"
if [ ! -f "$work/stamp" ] || [ "$(cat "$work/stamp")" != "$stamp" ]; then
    if [ -f "$work/changed" ]; then
        { cat "$work/changed"; printf '%s\n' "$changed"; } | sort -u | while read -r file; do
            if [ -f "$file" ]; then touch "$file"; fi
        done
    fi
    printf '%s\n' "$stamp" >"$work/stamp"
fi
printf '%s\n' "$changed" >"$work/changed"

# A build folder made for another checkout (another worktree path) cannot be reused: CMake refuses
# a cache whose source folder is not the one given.
if [ -d "$build" ] && [ "$(cat "$work/root" 2>/dev/null)" != "$root" ]; then
    rm -rf "$build"
fi
printf '%s\n' "$root" >"$work/root"

mkdir -p "$build"
cat >"$build/mull.yml" <<EOF
quiet: true
gitDiffRef: $base
gitProjectRoot: $root
gitDiffPaths:
  - $paths
includePaths:
  - '.*/$(printf '%s' "$paths" | sed 's/[.]/\\./g').*'
EOF

# The compiler check of CMake runs without the plugin, which the flags below add afterwards.
if [ ! -f "$build/build.ninja" ]; then
    say "configuring $build"
    DYLD_FALLBACK_LIBRARY_PATH="$llvm/lib" cmake -S "$root" -B "$build" -G Ninja \
        -DCMAKE_C_COMPILER="$llvm/bin/clang" -DCMAKE_CXX_COMPILER="$llvm/bin/clang++" \
        -DCMAKE_OSX_SYSROOT="$(xcrun --show-sdk-path)" >"$work/configure.log" 2>&1 ||
        { tail -20 "$work/configure.log" >&2; exit 1; }
fi
# clang 18 cannot read the SDK's libc++ or its Accelerate sparse headers: libc++ 18 comes from
# LIBCXX_DIR, the sparse constructs are made harmless by tools/mutation/mull-compat.h, and the
# launcher compiles the Accelerate sources with Apple clang.
cmake -DCMAKE_BUILD_TYPE=Debug \
    -DCMAKE_CXX_COMPILER_LAUNCHER="$root/tools/mutation/launcher.sh" \
    "-DCMAKE_CXX_FLAGS=-fpass-plugin=$plugin -g -grecord-command-line -O0 -fno-inline -nostdinc++ -isystem $libcxx/include/c++/v1 -include $root/tools/mutation/mull-compat.h" \
    "$build" >>"$work/configure.log" 2>&1 ||
    { tail -20 "$work/configure.log" >&2; exit 1; }

names=$(ctest --test-dir "$build" -N | awk '/Test +#/ {print $3}' | grep -E -e "$tests" || true)
total=$(printf '%s\n' "$names" | wc -l | tr -d ' ')
if [ -z "$names" ]; then
    echo "mutation: no CTest test matches MUTATION_TESTS=$tests" >&2
    exit 1
fi
say "building $total test programs"
rm -f "$work/ninja.rc"
{
    # shellcheck disable=SC2086
    if DYLD_FALLBACK_LIBRARY_PATH="$llvm/lib" ninja -C "$build" $names 2>&1; then
        echo 0 >"$work/ninja.rc"
    else
        echo $? >"$work/ninja.rc"
    fi
} | awk '
    BEGIN { last = 0 }
    /^\[[0-9]+\/[0-9]+\]/ {
        split($1, part, /[\[\]\/]/)
        now = 0
        "date +%s" | getline now
        close("date +%s")
        if (now - last >= 10) { printf "        build %s/%s\n", part[2], part[3]; last = now }
    }
    /error:|FAILED/ { print }
' >"$work/build.log" || true
if [ "$(cat "$work/ninja.rc" 2>/dev/null)" != 0 ]; then
    tail -20 "$work/build.log" >&2
    exit 1
fi
say "build done"

# One mull-runner per test program, one shared cache. Each program prints which mutants it killed
# and which survived; a mutant survives when no program killed it.
: >"$work/killed"
: >"$work/survived"
count=0
for name in $names; do
    count=$((count + 1))
    program=$(find "$build/tests" -type f -name "$name" | head -n 1)
    if [ -z "$program" ]; then
        echo "mutation: no test program named $name under $build/tests" >&2
        exit 1
    fi
    rm -f "$work/runner.rc"
    say "test program $count/$total: $name"
    (
        cd "$build"
        if DYLD_FALLBACK_LIBRARY_PATH="$llvm/lib" mull-runner --workers "$jobs" --timeout 120000 \
            --cache-path "$scratch/mull-cache.db" --allow-surviving \
            --reporters IDE --ide-reporter-show-killed "$program" 2>&1; then
            echo 0 >"$work/runner.rc"
        else
            echo $? >"$work/runner.rc"
        fi
    ) | awk -v name="$name" '
        # Progress bars: "[####----] 34/470. 1m27.4s". Print one line every 10 seconds of the
        # elapsed time they carry, with the rate and the time left.
        /\] [0-9]+\/[0-9]+\. / {
            n = $2; sub(/\/.*/, "", n)
            m = $2; sub(/.*\//, "", m); sub(/\..*/, "", m)
            t = $3; secs = 0
            if (t ~ /m/) { split(t, p, "m"); secs = p[1] * 60; t = p[2] }
            sub(/s.*/, "", t); secs += t
            if (secs >= next_print && n > 0) {
                left = secs * (m - n) / n
                printf "        %s: mutants %d/%d, %ds elapsed, about %ds left\n", name, n, m, secs, left
                next_print = secs + 10
            }
            next
        }
        { print }
    ' >"$work/run-$name.log"
    if [ "$(cat "$work/runner.rc" 2>/dev/null)" != 0 ]; then
        echo "mutation: mull-runner failed on $name (log: $work/run-$name.log)" >&2
        exit 1
    fi
    grep -E ': warning: Killed:' "$work/run-$name.log" | sort -u >>"$work/killed" || true
    grep -E ': warning: Survived:' "$work/run-$name.log" | sort -u >>"$work/survived" || true
done

sort -u "$work/killed" -o "$work/killed"
sort -u "$work/survived" -o "$work/survived"
# Same mutant, same text apart from the verdict word.
sed -E 's/: warning: (Killed|Survived):/: warning:/' "$work/killed" | sort -u >"$work/killed.key"
sed -E 's/: warning: (Killed|Survived):/: warning:/' "$work/survived" | sort -u >"$work/survived.key"
comm -13 "$work/killed.key" "$work/survived.key" >"$work/survivors"

# Nothing was mutated: a comment-only change, a new file Mull does not see until it is added to git, or
# a plugin or reporter that did not work. That is not a pass.
if [ ! -s "$work/killed.key" ] && [ ! -s "$work/survived.key" ] && [ "${MUTATION_ALLOW_EMPTY:-0}" != 1 ]; then
    echo "mutation: no mutant was run for the changed lines. Causes: a change without code, a new file not yet added to git, only $unmutated changed, or a plugin or reporter that did not work. MUTATION_ALLOW_EMPTY=1 accepts the run." >&2
    exit 1
fi

if [ -s "$work/survivors" ]; then
    echo "mutation: $(wc -l <"$work/survivors" | tr -d ' ') mutants survive:" >&2
    cat "$work/survivors" >&2
    exit 1
fi
say "mutation: every mutant of the changed lines is killed ($(wc -l <"$work/killed.key" | tr -d ' ') killed)"
