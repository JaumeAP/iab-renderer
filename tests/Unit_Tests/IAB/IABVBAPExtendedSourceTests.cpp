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

#include <cmath>

#include <cfloat>
#include <catch2/catch_test_macros.hpp>
#include "renderer/VBAPRenderer/VBAPRendererErrors.h"
#include "coreutils/CoreDefines.h"
#include "coreutils/Vector3.h"
#include <cmath>
#include <cstring>
#include "renderer/VBAPRenderer/VBAPRendererDataStructures.h"

using namespace IABVBAP;

namespace {
class IABVBAPExtendedSourceTest {
protected:
  virtual void SetUp() {}

  virtual void TearDown() {}

  void TestSetterGetterAPIs() {
    // Init both speaker count and channel count to 0 for testing extent
    // parameters
    //
    IABVBAP::vbapRendererExtendedSource extendedSource1(0, 0);
    IABVBAP::vbapRendererExtendedSource extendedSource2(0, 0);

    // Check defaults

    CHECK(std::fabs(double(static_cast<float>(extendedSource1.extSourceGain_)) -
                    double(static_cast<float>(1.0f))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(1.0f))));
    CHECK(std::fabs(double(static_cast<float>(extendedSource1.aperture_)) -
                    double(static_cast<float>(0.0f))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(0.0f))));
    CHECK(std::fabs(double(static_cast<float>(extendedSource1.divergence_)) -
                    double(static_cast<float>(0.0f))) <=
          double(4 * FLT_EPSILON * std::fabs(static_cast<float>(0.0f))));
    CHECK((extendedSource1.touched_) == (false));

    // Test Gain Set, Get API
    CHECK((kVBAPNoError) == (extendedSource1.SetGain(0.5f)));
    CHECK(std::fabs(double(static_cast<float>(0.5f)) -
                    double(static_cast<float>(extendedSource1.GetGain()))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(extendedSource1.GetGain()))));
    CHECK((kVBAPNoError) == (extendedSource1.SetGain(1.0f)));
    CHECK(std::fabs(double(static_cast<float>(1.0f)) -
                    double(static_cast<float>(extendedSource1.GetGain()))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(extendedSource1.GetGain()))));

    // Invalid tests
    CHECK((kVBAPParameterOutOfBoundsError) == (extendedSource1.SetGain(-0.5f)));
    CHECK((kVBAPParameterOutOfBoundsError) == (extendedSource1.SetGain(1.1f)));

    // Test Aperture Set, Get API
    CHECK((kVBAPNoError) == (extendedSource1.SetAperture(CoreUtils::kPI)));
    CHECK(
        std::fabs(double(static_cast<float>(CoreUtils::kPI)) -
                  double(static_cast<float>(extendedSource1.GetAperture()))) <=
        double(4 * FLT_EPSILON *
               std::fabs(static_cast<float>(extendedSource1.GetAperture()))));
    CHECK((kVBAPNoError) == (extendedSource1.SetAperture(0.0f)));
    CHECK(
        std::fabs(double(static_cast<float>(0.0f)) -
                  double(static_cast<float>(extendedSource1.GetAperture()))) <=
        double(4 * FLT_EPSILON *
               std::fabs(static_cast<float>(extendedSource1.GetAperture()))));

    // Invalid tests
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetAperture(-0.5f)));
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetAperture(CoreUtils::kPI + 0.1f)));

    // Test Divergence Set, Get API
    CHECK((kVBAPNoError) ==
          (extendedSource1.SetDivergence(CoreUtils::kPI / 2)));
    CHECK(
        std::fabs(
            double(static_cast<float>(CoreUtils::kPI / 2)) -
            double(static_cast<float>(extendedSource1.GetDivergence()))) <=
        double(4 * FLT_EPSILON *
               std::fabs(static_cast<float>(extendedSource1.GetDivergence()))));
    CHECK((kVBAPNoError) == (extendedSource1.SetDivergence(0.0f)));
    CHECK(
        std::fabs(
            double(static_cast<float>(0.0f)) -
            double(static_cast<float>(extendedSource1.GetDivergence()))) <=
        double(4 * FLT_EPSILON *
               std::fabs(static_cast<float>(extendedSource1.GetDivergence()))));

    // Invalid tests
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetDivergence(-0.5f)));
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetDivergence(CoreUtils::kPI / 2 + 0.1f)));

    // Check touched_

    // Default setting
    CHECK((extendedSource1.touched_) == (false));

    // Set to true
    extendedSource1.touched_ = true;
    CHECK((extendedSource1.touched_) == (true));

    // Default local gain vector size
    CHECK((0u) == (extendedSource1.renderedSpeakerGains_.size()));

    extendedSource1.renderedSpeakerGains_.push_back(0.5f);
    extendedSource1.renderedSpeakerGains_.push_back(1.0f);
    CHECK((2u) == (extendedSource1.renderedSpeakerGains_.size()));
    CHECK(std::fabs(double(static_cast<float>(0.5f)) -
                    double(static_cast<float>(
                        extendedSource1.renderedSpeakerGains_[0]))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(
                     extendedSource1.renderedSpeakerGains_[0]))));
    CHECK(std::fabs(double(static_cast<float>(1.0f)) -
                    double(static_cast<float>(
                        extendedSource1.renderedSpeakerGains_[1]))) <=
          double(4 * FLT_EPSILON *
                 std::fabs(static_cast<float>(
                     extendedSource1.renderedSpeakerGains_[1]))));

    // Test position Get,, Set APIs

    /*

     x   Range [-1.0, 1.0]
     y   Range [-1.0, 1.0]
     z   Range [0.0, 1.0]

     */

    CoreUtils::Vector3 pos1(0, 1, 0); // x, y, z
    CoreUtils::Vector3 pos2(0, 0, 0);

    // Check default (0, 1, 0)
    pos2 = extendedSource1.GetPosition();
    CHECK((pos1 == pos2));

    // Position vector x,, y, z component at minimum value
    pos1 = CoreUtils::Vector3(-1.0f, -1.0f, 0.0f);
    CHECK((kVBAPNoError) == (extendedSource1.SetPosition(pos1)));
    CHECK((CoreUtils::Vector3(-1.0f, -1.0f, 0.0f) ==
           extendedSource1.GetPosition()));

    // Position vector x,, y, z component at maximum value
    pos1 = CoreUtils::Vector3(1.0f, 1.0f, 1.0f);
    CHECK((kVBAPNoError) == (extendedSource1.SetPosition(pos1)));
    CHECK((CoreUtils::Vector3(1.0f, 1.0f, 1.0f) ==
           extendedSource1.GetPosition()));

    // Position vector x,, y, z component at arbitrary x,y,z values (0.5, 0.6,
    // 0.7)
    pos1 = CoreUtils::Vector3(0.5f, 0.6f, 0.7f);
    CHECK((kVBAPNoError) == (extendedSource1.SetPosition(pos1)));
    CHECK((CoreUtils::Vector3(0.5f, 0.6f, 0.7f) ==
           extendedSource1.GetPosition()));

    // Invalid tests

    // Invalid x values
    pos1 = CoreUtils::Vector3(-1.1f, 0.0f, 0.0f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));
    pos1 = CoreUtils::Vector3(1.1f, 0.0f, 0.0f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));

    // Invalid y values
    pos1 = CoreUtils::Vector3(0.0f, -1.1f, 0.0f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));
    pos1 = CoreUtils::Vector3(0.0f, 1.1f, 0.0f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));

    // Invalid y values
    pos1 = CoreUtils::Vector3(0.0f, 0.0f, -0.1f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));
    pos1 = CoreUtils::Vector3(0.0f, 0.0f, 1.1f);
    CHECK((kVBAPParameterOutOfBoundsError) ==
          (extendedSource1.SetPosition(pos1)));

    // Set extendedSource1 parameters to arbitrary values
    pos1 = CoreUtils::Vector3(0.1f, 0.2f, 0.3f);
    CHECK((kVBAPNoError) == (extendedSource1.SetPosition(pos1)));
    CHECK((kVBAPNoError) == (extendedSource1.SetGain(0.5f)));
    CHECK((kVBAPNoError) == (extendedSource1.SetAperture(0.5f)));
    CHECK((kVBAPNoError) == (extendedSource1.SetDivergence(0.6f)));

    // Set extendedSource2 parameters to same values as extendedSource1
    pos1 = CoreUtils::Vector3(0.1f, 0.2f, 0.3f);
    CHECK((kVBAPNoError) == (extendedSource2.SetPosition(pos1)));
    CHECK((kVBAPNoError) == (extendedSource2.SetGain(0.5f)));
    CHECK((kVBAPNoError) == (extendedSource2.SetAperture(0.5f)));
    CHECK((kVBAPNoError) == (extendedSource2.SetDivergence(0.6f)));

    // Test HasSameRenderingParams. This checks two extended sources having same
    // aperture, divergence and position
    CHECK((true) == (extendedSource1.HasSameRenderingParams(&extendedSource2)));

    // Different position
    pos2 = CoreUtils::Vector3(0.0f, 0.2f, 0.3f);
    CHECK((kVBAPNoError) == (extendedSource2.SetPosition(pos2)));
    CHECK((false) ==
          (extendedSource1.HasSameRenderingParams(&extendedSource2)));
    CHECK((kVBAPNoError) ==
          (extendedSource2.SetPosition(pos1))); // restore position

    // Different Aperture
    CHECK((kVBAPNoError) == (extendedSource2.SetAperture(0.4f)));
    CHECK((false) ==
          (extendedSource1.HasSameRenderingParams(&extendedSource2)));
    CHECK((kVBAPNoError) == (extendedSource2.SetAperture(0.6f)));

    // Different Divergence
    CHECK((kVBAPNoError) == (extendedSource2.SetDivergence(0.4f)));
    CHECK((false) ==
          (extendedSource1.HasSameRenderingParams(&extendedSource2)));
    CHECK((kVBAPNoError) == (extendedSource2.SetDivergence(0.6f)));

    // Should be identical again
    CHECK((false) ==
          (extendedSource1.HasSameRenderingParams(&extendedSource2)));
  }

private:
};
} // namespace

namespace {
class IABVBAPExtendedSourceTest_TestAPIs_Test
    : public IABVBAPExtendedSourceTest {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
    TearDown();
  }
};
} // namespace
void IABVBAPExtendedSourceTest_TestAPIs_Test::TestBody() {
  TestSetterGetterAPIs();
}

TEST_CASE("IABVBAPExtendedSourceTests_IABVBAPExtendedSourceTest: TestAPIs") {
  IABVBAPExtendedSourceTest_TestAPIs_Test aTest;
  aTest.Run();
}
