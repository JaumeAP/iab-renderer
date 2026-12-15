cmake_minimum_required (VERSION 3.9)
project(IABLib)

# library

file(GLOB_RECURSE LIB_SRC_FILES CONFIGURE_DEPENDS src/lib/*.cpp)

if(NOT APPLE) 
  list(REMOVE_ITEM LIB_SRC_FILES ${PROJECT_SOURCE_DIR}/src/lib/coreutils/VectDSPMacAccelerate.cpp)
endif()

# Two libraries. IABLibCore (IABLib::core): the element model, parser, packer, validator, DLC, bit and byte streams
# and wave helpers; it needs no framework. IABLib (IABLib::renderer): the renderers and their configuration
# (renderer/, renderutils/, the VectDSP vector code), on top of IABLibCore.
set(LIB_CORE_SRC_FILES ${LIB_SRC_FILES})
list(FILTER LIB_CORE_SRC_FILES EXCLUDE REGEX "/src/lib/(renderer|renderutils)/|/src/lib/coreutils/VectDSP")
set(LIB_RENDERER_SRC_FILES ${LIB_SRC_FILES})
list(REMOVE_ITEM LIB_RENDERER_SRC_FILES ${LIB_CORE_SRC_FILES})

add_library(IABLibCore ${LIB_CORE_SRC_FILES})
add_library(IABLib::core ALIAS IABLibCore)
set_target_properties(IABLibCore PROPERTIES EXPORT_NAME core)
target_include_directories(IABLibCore PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src/lib>
  $<INSTALL_INTERFACE:include/IABLib> $<INSTALL_INTERFACE:include/IABLib/lib>)

add_library(${PROJECT_NAME} ${LIB_RENDERER_SRC_FILES})
add_library(IABLib::renderer ALIAS ${PROJECT_NAME})
set_target_properties(${PROJECT_NAME} PROPERTIES EXPORT_NAME renderer)
target_link_libraries(${PROJECT_NAME} PUBLIC IABLibCore)

# The multi-threaded renderer (IABRendererMTInterface, enabled by IABDataTypes.h on Linux and macOS), on POSIX threads
find_package(Threads REQUIRED)
target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)

if(APPLE)
  find_library(ACCEL_UNIT Accelerate)
  if (NOT ACCEL_UNIT)
    message(FATAL_ERROR "MacOS Accelerate Framework not found")
  endif()
  # By name, not by the path find_library found, so that the installed package does not hold the SDK's path.
  target_link_libraries(${PROJECT_NAME} PUBLIC "-framework Accelerate")
endif()

install(TARGETS IABLibCore ${PROJECT_NAME} EXPORT IABLibTargets LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include/IABLib FILES_MATCHING PATTERN "*.h")
install(DIRECTORY src/lib/ DESTINATION include/IABLib/lib FILES_MATCHING PATTERN "*.h")
install(EXPORT IABLibTargets NAMESPACE IABLib:: DESTINATION lib/cmake/IABLib)
install(FILES cmake/IABLibConfig.cmake DESTINATION lib/cmake/IABLib)
# The loudspeaker configurations of the renderer, read at run time: IABLib_CONFIGURATIONS_DIR in the package.
install(DIRECTORY configurations/ DESTINATION share/IABLib/configurations)

# sample app

file(GLOB_RECURSE APP_SRC_FILES CONFIGURE_DEPENDS src/apps/RendererExample/*.cpp)

add_executable(RenderExample ${APP_SRC_FILES})
target_link_libraries(RenderExample ${PROJECT_NAME} pthread)

# documentation

find_package(Doxygen)

if(DOXYGEN_FOUND)
  set(DOXYGEN_EXTRACT_ALL YES)
  set(DOXYGEN_EXTRACT_PRIVATE YES)
  set(DOXYGEN_GENERATE_TREEVIEW YES)

  doxygen_add_docs(doxygen include src/lib)
endif()

# tests: XCTest bundles (tests/Unit_Tests/*.mm and the GoogleTest sources), built and run by tools/test_units.py.
