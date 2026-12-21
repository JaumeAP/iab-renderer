# The unit tests of upstream, on Catch2 v3: one executable per source file, each one CTest test. The tests write their
# files (*.bin) into the working directory, a folder of the build tree.

find_package(Catch2 3 REQUIRED)

file(GLOB_RECURSE UPSTREAM_UNIT_TESTS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
# The tests of the multi-threaded renderer need it (IAB_RENDERER_MT).
if(NOT IAB_RENDERER_MT)
  list(FILTER UPSTREAM_UNIT_TESTS EXCLUDE REGEX "MT[A-Za-z]*Tests\\.cpp$")
endif()
set(UPSTREAM_RUN_DIR ${CMAKE_CURRENT_BINARY_DIR}/run)
file(MAKE_DIRECTORY ${UPSTREAM_RUN_DIR})

foreach(source IN LISTS UPSTREAM_UNIT_TESTS)
  get_filename_component(name ${source} NAME_WE)
  set(name upstream_${name})
  add_executable(${name} ${source})
  target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/tests/test_data)
  target_link_libraries(${name} PRIVATE IABLib Catch2::Catch2WithMain)
  target_compile_options(${name} PRIVATE ${IABLIB_CHECK_WARNINGS})
  # The Accelerate tests of the vector code, as the library's own definition is private to it.
  if(IAB_RENDERER_ACCELERATE)
    target_compile_definitions(${name} PRIVATE USE_MAC_ACCELERATE)
  endif()
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${UPSTREAM_RUN_DIR})
endforeach()
