#!/bin/sh
# CMake compiler launcher of tools/mutation.sh: CMake puts it in front of every C++ compile command.
#
# The Accelerate sources need the SDK's own libc++ and clang builtins that clang 18 (the one Mull
# needs) lacks, so they are compiled by Apple clang without the Mull plugin and without the libc++
# 18 headers. Every other source goes to the compiler CMake chose.

libcxx=${LIBCXX_DIR:-$HOME/.local/opt/libcxx-18.1.8}/include/c++/v1
# The source compiled without Mull (tools/mutation.sh passes the name, which it also warns about).
plain=${MUTATION_UNMUTATED:-VectDSPMacAccelerate.cpp}

case " $* " in
*"/$plain "*)
    shift # the compiler CMake chose
    count=$#
    while [ "$count" -gt 0 ]; do
        arg=$1
        shift
        count=$((count - 1))
        case "$arg" in
        -fpass-plugin=* | -nostdinc++) continue ;;
        -include)
            # the clang 19 compatibility header: Apple clang has the real builtins
            if [ "$count" -gt 0 ] && [ "${1##*/}" = "mull-compat.h" ]; then
                shift
                count=$((count - 1))
                continue
            fi
            ;;
        -isystem)
            if [ "$count" -gt 0 ] && [ "$1" = "$libcxx" ]; then
                shift
                count=$((count - 1))
                continue
            fi
            ;;
        esac
        set -- "$@" "$arg"
    done
    exec /usr/bin/clang++ "$@"
    ;;
*)
    exec "$@"
    ;;
esac
