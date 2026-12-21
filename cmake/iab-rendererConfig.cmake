# The iab-renderer package. iab-renderer::core: the element model, parser, packer, validator and DLC, with no framework.
# iab-renderer::renderer: the renderers and their configuration, on top of iab-renderer::core (Accelerate when built with it, POSIX threads). Both
# carry the public headers (include/IABLib) and the library's internal headers (include/IABLib/lib, the src/lib tree).
include(CMakeFindDependencyMacro)
# Threads only when the package was built with the multi-threaded renderer (IAB_RENDERER_MT).
if(@IAB_RENDERER_MT@)
  find_dependency(Threads)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/iab-rendererTargets.cmake")
# The renderer configurations installed with the package (configurations/ of the source tree).
get_filename_component(iab-renderer_CONFIGURATIONS_DIR "${CMAKE_CURRENT_LIST_DIR}/../../../share/IABLib/configurations" ABSOLUTE)
