# Introduction

IABLib is a C++ library for creating, parsing and rendering IAB essence, as
specified in SMPTE ST 2098-2.

# License

See [LICENSE](./LICENSE).

# Documentation

Documentation is provided inline using [Doxygen](https://www.doxygen.nl/)
conventions. The build system can generate an HTML rendering.

# Examples

The [unit tests](./tests) and the [render-to-files application](./src/apps/)
illustrate the use of the library.

# Dependencies

The library has no runtime dependencies.

The following development dependencies exist:

- [Catch2](https://github.com/catchorg/Catch2) v3 (unit tests, under CTest)
- [CMake](https://cmake.org/) and [Ninja](https://ninja-build.org/) (build)
- [Doxygen](https://www.doxygen.nl/) (documentation)
