// Force-included in the Mull build only. The macOS SDK's Accelerate sparse
// headers use clang 19 constructs that clang 18 (the one Mull 0.39.2 needs)
// lacks; the tests never take those branches.
#ifndef MULL_COMPAT_H
#define MULL_COMPAT_H
#define __builtin_available(...) 1
#define __builtin_verbose_trap(...) __builtin_trap()
#endif
