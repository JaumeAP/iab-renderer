# The unit tests of IABLib on Catch2 v3: one executable per source file, each one CTest test. Any file a test writes
# goes into the working directory, a folder of the build tree.

find_package(Catch2 3 REQUIRED)

set(UNIT_RUN_DIR ${CMAKE_CURRENT_BINARY_DIR}/run)
file(MAKE_DIRECTORY ${UNIT_RUN_DIR})

set(IABLIB_UNIT_TESTS
    DLC/DLCSimpleEncoderPredictionTests.cpp
    IAB/IABElementsValidationTests.cpp
    IAB/IABFloatPanTests.cpp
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
    renderutils/RendererConfigurationPairTests.cpp
    renderutils/RendererConfigurationAccessors_Test.cpp
    renderutils/RendererConfiguration_Test.cpp
    renderutils/VirtualSourceTree_Print_Test.cpp
    renderutils/VirtualSourceTree_Test.cpp)

foreach(source IN LISTS IABLIB_UNIT_TESTS)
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
  add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${UNIT_RUN_DIR})
endforeach()
