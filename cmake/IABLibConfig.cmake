# The IABLib package. IABLib::core: the element model, parser, packer, validator and DLC, with no framework.
# IABLib::renderer: the renderers and their configuration, on top of IABLib::core (Accelerate, POSIX threads). Both
# carry the public headers (include/IABLib) and the library's internal headers (include/IABLib/lib, the src/lib tree).
include(CMakeFindDependencyMacro)
find_dependency(Threads)
include("${CMAKE_CURRENT_LIST_DIR}/IABLibTargets.cmake")
