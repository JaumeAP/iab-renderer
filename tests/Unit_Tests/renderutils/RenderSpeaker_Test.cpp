/*======================================================================*
    Copyright (c) 2015-2023 DTS, Inc. and its affiliates.

    Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice,
 this list of conditions and the following disclaimer.

    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    3. Neither the name of the copyright holder nor the names of its
 contributors may be used to endorse or promote products derived from this
 software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *======================================================================*/

//
// RenderSpeaker_Test.cpp
// Unit Test
//

#include <catch2/catch_test_macros.hpp>
#include "coreutils/Vector3.h"
#include <cfloat>
#include <cmath>
#include <cstring>
#include <math.h>
#include <vector>

#include "renderutils/RenderSpeaker.h"
#include "coreutils/CoreDefines.h"

using namespace RenderUtils;

namespace {

class RenderSpeaker_Test {
protected:
  // Set up test variables and configuration
  void SetUp() {}

  // **********************************************
  // RendereSpeaker get API tests
  // **********************************************

  void TestGetAPIs() {

    CoreUtils::Vector3 pos;

    // *******************************
    // Test get APIs
    // *******************************

    // Speaker with channel index = -1, output index = 1. Arbitrary speaker
    // azimuth and elevation -30 and 45
    RenderSpeaker const testSpeaker1 =
        RenderSpeaker("TestSpeaker1", -1, 1, -30.0f, 45.0f, "TestSpeaker1_URI");

    // Check getChannel API
    CHECK((-1) == (testSpeaker1.getChannel()));

    // Check getRendererOutputIndex API
    CHECK((1) == (testSpeaker1.getRendererOutputIndex()));

    // check getAzim API
    CHECK(std::fabs(double(static_cast<float>(-30.0f)) -
                    double(static_cast<float>(testSpeaker1.getAzimuth()))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(testSpeaker1.getAzimuth()))));

    // check getElevation API
    CHECK(std::fabs(double(static_cast<float>(45.0f)) -
                    double(static_cast<float>(testSpeaker1.getElevation()))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(testSpeaker1.getElevation()))));

    // Check getName API
    CHECK((std::strcmp("TestSpeaker1", testSpeaker1.getName().c_str())) == (0));

    // Check getURI API
    CHECK((std::strcmp("TestSpeaker1_URI", testSpeaker1.getURI().c_str())) ==
          (0));

    // Check getPosition API

    // Calculate expected x,y,z coordinates (as in RenderSpeaker)
    float const theta = -30.0f * CoreUtils::kPI / 180.0f;
    float const phi = 45.0f * CoreUtils::kPI / 180.0f;

    float const x = sin(theta) * cos(phi);
    float const y = cos(theta) * cos(phi);
    float const z = sin(phi);

    pos = testSpeaker1.getPosition();
    CHECK(std::fabs(double(static_cast<float>(x)) -
                    double(static_cast<float>(pos.getX()))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(pos.getX()))));
    CHECK(std::fabs(double(static_cast<float>(y)) -
                    double(static_cast<float>(pos.getY()))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(pos.getY()))));
    CHECK(std::fabs(double(static_cast<float>(z)) -
                    double(static_cast<float>(pos.getZ()))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(pos.getZ()))));
  }

  void TestDownMixAPIs() {
    // *******************************
    // Test default downmix using testSpeaker1
    // This speaker has channel index > -1, so should contain a single downmix :
    // ch = 0, coefficient = 1
    // *******************************

    RenderSpeaker const testSpeaker1 =
        RenderSpeaker("TestSpeaker1", 10, 5, 0.0f, 0.0f, "TestSpeaker1_URI");
    CHECK((10) == (testSpeaker1.getChannel()));

    // Check default downmix, with channel index > -1, should be true
    CHECK((static_cast<bool>(testSpeaker1.hasDownmix())));

    std::vector<DownmixValue> downMix;
    downMix = testSpeaker1.getNormalizedDownmixValues();
    CHECK((static_cast<size_t>(1)) == (downMix.size()));
    CHECK((10) == (downMix[0].ch_));
    CHECK(std::fabs(double(static_cast<float>(1.0f)) -
                    double(static_cast<float>(downMix[0].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(downMix[0].coefficient_))));

    // *******************************
    // Test addDownMix API using testSpeaker2
    // This speaker has channel index = -1, so speaker no downmix to start with
    // *******************************

    RenderSpeaker testSpeaker2 = RenderSpeaker("TestSpeaker2", -1, -1, -30.0f,
                                               45.0f, "TestSpeaker2_URI");

    // Check default downmix, with channel index = -1, should be none
    CHECK_FALSE((static_cast<bool>(testSpeaker2.hasDownmix())));

    // Set down mix values
    DownmixValue const downMix1 = DownmixValue(1, 0.3f);
    DownmixValue const downMix2 = DownmixValue(2, 0.7f);
    testSpeaker2.addDownMixValue(downMix1);
    testSpeaker2.addDownMixValue(downMix2);
    testSpeaker2.normalizeDownMixValues();

    downMix.clear();
    downMix = testSpeaker2.getNormalizedDownmixValues();
    CHECK((static_cast<size_t>(2)) == (downMix.size()));
    CHECK((1) == (downMix[0].ch_));
    // The values should be L2 normalized
    CHECK(std::fabs(double(static_cast<float>(1.)) -
                    double(static_cast<float>(
                        downMix[0].coefficient_ * downMix[0].coefficient_ +
                        downMix[1].coefficient_ * downMix[1].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(
                     downMix[0].coefficient_ * downMix[0].coefficient_ +
                     downMix[1].coefficient_ * downMix[1].coefficient_))));
    CHECK(std::fabs(double(static_cast<float>(0.3939193f)) -
                    double(static_cast<float>(downMix[0].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(downMix[0].coefficient_))));
    CHECK((2) == (downMix[1].ch_));
    CHECK(std::fabs(double(static_cast<float>(0.9191449f)) -
                    double(static_cast<float>(downMix[1].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(downMix[1].coefficient_))));

    // Test getMixmaps API
    const std::vector<DownmixValue> &downMixList = testSpeaker2.getMixmaps();

    CHECK((static_cast<size_t>(2)) == (downMixList.size()));
    CHECK((1) == (downMixList[0].ch_));
    CHECK(std::fabs(double(static_cast<float>(0.3f)) -
                    double(static_cast<float>(downMixList[0].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(downMixList[0].coefficient_))));
    CHECK((2) == (downMixList[1].ch_));
    CHECK(std::fabs(double(static_cast<float>(0.7f)) -
                    double(static_cast<float>(downMixList[1].coefficient_))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(downMixList[1].coefficient_))));
  }

private:
};

class RenderSpeaker_Test_Test_GetAPIs_Test : public RenderSpeaker_Test {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
  }
};
void RenderSpeaker_Test_Test_GetAPIs_Test::TestBody() { TestGetAPIs(); }

class RenderSpeaker_Test_Test_DownMix_APIs_Test : public RenderSpeaker_Test {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
  }
};
void RenderSpeaker_Test_Test_DownMix_APIs_Test::TestBody() {
  TestDownMixAPIs();
}

} // namespace

TEST_CASE("RenderSpeaker_Test_RenderSpeaker_Test: Test_GetAPIs") {
  RenderSpeaker_Test_Test_GetAPIs_Test aTest;
  aTest.Run();
}
TEST_CASE("RenderSpeaker_Test_RenderSpeaker_Test: Test_DownMix_APIs") {
  RenderSpeaker_Test_Test_DownMix_APIs_Test aTest;
  aTest.Run();
}
