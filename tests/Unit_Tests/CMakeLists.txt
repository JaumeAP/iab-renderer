# The unit tests of IABLib on Catch2 v3: one executable per source file, each one CTest test. Any file a test writes
# goes into the working directory, a folder of the build tree.

find_package(Catch2 3 REQUIRED)

set(UNIT_RUN_DIR ${CMAKE_CURRENT_BINARY_DIR}/run)
file(MAKE_DIRECTORY ${UNIT_RUN_DIR})

set(IABLIB_UNIT_TESTS
    DLC/DLCSimpleEncoderPredictionTests.cpp
    IAB/IABElementsValidationTests.cpp
    IAB/IABInteriorTests.cpp
    IAB/IABRendererObjectZoneTests.cpp
    IAB/IABRendererSceneTests.cpp
    IAB/IABTransformTests.cpp
    IAB/IABVBAPCacheDownmixTests.cpp
    IAB/IABVBAPCoordinatesTests.cpp
    IAB/IABVBAPExtendedSourceTests.cpp
    IAB/IABVBAPGainValueTests.cpp
    IAB/IABVBAPLFETests.cpp
    IAB/IABVBAPObjectTests.cpp
    IAB/IABVBAPRendererAPITest.cpp
    commonstream/BitStreamRawBufferTests.cpp
    commonstream/ByteStreamRawBufferTests.cpp
    commonstream/CRC16StateTests.cpp
    commonstream/RawStreamTests.cpp
    coreutils/VectDSPRampTests.cpp
    renderutils/RenderSpeaker_Test.cpp
    renderutils/RendererConfigurationAccessors_Test.cpp
    renderutils/RendererConfiguration_Test.cpp
    renderutils/VirtualSourceTree_Print_Test.cpp
    renderutils/VirtualSourceTree_Test.cpp)

# The optional tests: their executables are always built, and registered with CTest only when the option
# IAB_SHIPPED_CONFIG_TESTS is ON. They read the files of configurations/. A new optional test goes into this list.
set(IABLIB_OPTIONAL_UNIT_TESTS
    IAB/IABShippedConfigurationStressTests.cpp
    IAB/IABShippedConfigurationTests.cpp)

foreach(source IN LISTS IABLIB_UNIT_TESTS IABLIB_OPTIONAL_UNIT_TESTS)
  get_filename_component(name ${source} NAME_WE)
  add_executable(${name} ${source})
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/renderutils
                                             ${PROJECT_SOURCE_DIR}/tests/test_data)
  # The stream tests need the core library only; the others test the renderers.
  if(source MATCHES "^commonstream/")
    target_link_libraries(${name} PRIVATE IABLibCore Catch2::Catch2WithMain)
  else()
    target_link_libraries(${name} PRIVATE IABLib Catch2::Catch2WithMain)
  endif()
  target_compile_options(${name} PRIVATE ${IABLIB_CHECK_WARNINGS})
  if(source IN_LIST IABLIB_OPTIONAL_UNIT_TESTS)
    target_compile_definitions(${name} PRIVATE IAB_TEST_CONFIGURATIONS_DIR="${PROJECT_SOURCE_DIR}/configurations")
    if(NOT IAB_SHIPPED_CONFIG_TESTS)
      continue()
    endif()
  endif()
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${UNIT_RUN_DIR})
endforeach()
