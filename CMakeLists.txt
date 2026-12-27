cmake_minimum_required(VERSION 3.28)
project(IABLib VERSION 2.0.0)
# The generated build standard (C++17, warnings as errors, hardening) applies to the targets of this repository only
# when it is the top-level project, not when a consumer adds it with add_subdirectory or FetchContent.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  include(cmake/BuildStandard.cmake)
endif()

if(NOT DEFINED CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

# The checks of tools/check.sh: its sanitizer builds (asan: address and undefined behaviour; tsan: threads) and the
# option IABLIB_STRICT_WARNINGS, which it passes. The build standard above now turns the same warnings into errors on every
# target of the top-level project, the sample app included, so the option adds nothing there; it stays for check.sh.
option(IABLIB_STRICT_WARNINGS "Treat the warnings of tools/check.sh as errors" OFF)
set(IABLIB_SANITIZE "" CACHE STRING "Sanitizer build: empty, asan or tsan")
# The multi-threaded renderer (IABRendererMTInterface). OFF builds the single-threaded renderer only.
option(IAB_RENDERER_MT "Build the multi-threaded renderer (IABRendererMTInterface)" ON)
# The vector code of the renderer on the Apple Accelerate framework (vDSP). ON by default on macOS, OFF elsewhere: the
# portable VectDSP is used then, and this option neither searches for nor links the framework (the build standard links
# it into every target of a top-level macOS build).
option(IAB_RENDERER_ACCELERATE "Use the Apple Accelerate framework (vDSP) for the renderer's vector code" ${APPLE})
# On the two libraries only (the tests and the sample app get the same flags from the build standard of a top-level
# build); in a subproject build this is the only place that sets them.
set(IABLIB_CHECK_WARNINGS "")
if(IABLIB_STRICT_WARNINGS)
  set(IABLIB_CHECK_WARNINGS -Wall -Wextra -Wshadow -Wconversion -Wsign-conversion -Werror)
endif()
if(IABLIB_SANITIZE STREQUAL "asan")
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=address,undefined)
elseif(IABLIB_SANITIZE STREQUAL "tsan")
  add_compile_options(-fsanitize=thread -fno-omit-frame-pointer -g)
  add_link_options(-fsanitize=thread)
elseif(NOT IABLIB_SANITIZE STREQUAL "")
  message(FATAL_ERROR "IABLIB_SANITIZE must be empty, asan or tsan, not ${IABLIB_SANITIZE}")
endif()

# library

file(GLOB_RECURSE LIB_SRC_FILES CONFIGURE_DEPENDS src/lib/*.cpp)

if(NOT IAB_RENDERER_ACCELERATE)
  list(REMOVE_ITEM LIB_SRC_FILES ${PROJECT_SOURCE_DIR}/src/lib/coreutils/VectDSPMacAccelerate.cpp)
endif()

# Two libraries. IABLibCore (iab-renderer::core): the element model, parser, packer, validator, DLC, bit and byte streams
# and wave helpers; its code uses no framework. IABLib (iab-renderer::renderer): the renderers and their configuration
# (renderer/, renderutils/, the VectDSP vector code), on top of IABLibCore.
set(LIB_CORE_SRC_FILES ${LIB_SRC_FILES})
list(FILTER LIB_CORE_SRC_FILES EXCLUDE REGEX "/src/lib/(renderer|renderutils)/|/src/lib/coreutils/VectDSP")
set(LIB_RENDERER_SRC_FILES ${LIB_SRC_FILES})
list(REMOVE_ITEM LIB_RENDERER_SRC_FILES ${LIB_CORE_SRC_FILES})
if(NOT IAB_RENDERER_MT)
  list(REMOVE_ITEM LIB_RENDERER_SRC_FILES ${PROJECT_SOURCE_DIR}/src/lib/renderer/IABRendererMT.cpp
       ${PROJECT_SOURCE_DIR}/src/lib/renderer/ChannelGainsProcessor/ChannelGainsProcessorMT.cpp)
endif()

add_library(IABLibCore ${LIB_CORE_SRC_FILES})
add_library(iab-renderer::core ALIAS IABLibCore)
set_target_properties(IABLibCore PROPERTIES EXPORT_NAME core)
target_include_directories(IABLibCore PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src/lib>
  $<INSTALL_INTERFACE:include/IABLib> $<INSTALL_INTERFACE:include/IABLib/lib>)

add_library(${PROJECT_NAME} ${LIB_RENDERER_SRC_FILES})
add_library(iab-renderer::renderer ALIAS ${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES EXPORT_NAME renderer)
target_link_libraries(${PROJECT_NAME} PUBLIC IABLibCore)
target_compile_options(IABLibCore PRIVATE ${IABLIB_CHECK_WARNINGS})
target_compile_options(${PROJECT_NAME} PRIVATE ${IABLIB_CHECK_WARNINGS})

# The multi-threaded renderer (IABRendererMTInterface, enabled by IABDataTypes.h on Linux and macOS), on POSIX threads.
# With IAB_RENDERER_MT OFF, IAB_RENDERER_MT_DISABLED hides it from the library and from every consumer of the package.
if(IAB_RENDERER_MT)
  find_package(Threads REQUIRED)
  target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)
else()
  target_compile_definitions(IABLibCore PUBLIC IAB_RENDERER_MT_DISABLED)
endif()

if(IAB_RENDERER_ACCELERATE)
  find_library(ACCEL_UNIT Accelerate)
  if (NOT ACCEL_UNIT)
    message(FATAL_ERROR "MacOS Accelerate Framework not found")
  endif()
  # By name, not by the path find_library found, so that the installed package does not hold the SDK's path.
  target_link_libraries(${PROJECT_NAME} PUBLIC "-framework Accelerate")
  target_compile_definitions(${PROJECT_NAME} PRIVATE USE_MAC_ACCELERATE)
endif()

install(TARGETS IABLibCore ${PROJECT_NAME} EXPORT iab-rendererTargets LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include/IABLib FILES_MATCHING PATTERN "*.h")
install(DIRECTORY src/lib/ DESTINATION include/IABLib/lib FILES_MATCHING PATTERN "*.h")
install(EXPORT iab-rendererTargets NAMESPACE iab-renderer:: DESTINATION lib/cmake/iab-renderer)
configure_file(cmake/iab-rendererConfig.cmake ${CMAKE_CURRENT_BINARY_DIR}/iab-rendererConfig.cmake @ONLY)
# The package version, so that a consumer can ask for an exact one: find_package(iab-renderer 2.0.0 CONFIG).
include(CMakePackageConfigHelpers)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/iab-rendererConfigVersion.cmake COMPATIBILITY SameMajorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/iab-rendererConfig.cmake ${CMAKE_CURRENT_BINARY_DIR}/iab-rendererConfigVersion.cmake
        DESTINATION lib/cmake/iab-renderer)
# The loudspeaker configurations of the renderer, read at run time: iab-renderer_CONFIGURATIONS_DIR in the package.
install(DIRECTORY configurations/ DESTINATION share/IABLib/configurations)

# sample app

file(GLOB_RECURSE APP_SRC_FILES CONFIGURE_DEPENDS src/apps/RendererExample/*.cpp)

add_executable(RenderExample ${APP_SRC_FILES})
target_link_libraries(RenderExample ${PROJECT_NAME})

# documentation

find_package(Doxygen)

if(DOXYGEN_FOUND)
  set(DOXYGEN_EXTRACT_ALL YES)
  set(DOXYGEN_EXTRACT_PRIVATE YES)
  set(DOXYGEN_GENERATE_TREEVIEW YES)

  doxygen_add_docs(doxygen include src/lib)
endif()

# tests: the unit tests on Catch2 (tests/Unit_Tests and the upstream tests of tests/Upstream_Unit_Tests), under
# CTest, when this is the top-level project

if(PROJECT_IS_TOP_LEVEL)
  include(CTest)
  if(BUILD_TESTING)
    add_subdirectory(tests/Unit_Tests)
    add_subdirectory(tests/Upstream_Unit_Tests)
  endif()
endif()
