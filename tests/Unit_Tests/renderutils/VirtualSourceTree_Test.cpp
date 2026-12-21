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
// Tests the VirtualSourceTree class
// Unit Test
//
/**
 *
 * Test Objective
 *
 *  - Unit test to validate the averageGainsOverRange function used in
 *    the VBAP renderer through a set of nominal, programmed cases, the
 *    function returns the number of virtual sources that were averaged
 *
 * Preconditions
 *
 *  - None, the test is self-contained
 *
 * Test Steps
 *
 *  - Virtual source renderer is configured with a virtual
 *    source tree containing a predefined set of animated
 *    theta values, fixed phi, and speaker gains set to
 *    0.0 fullscale
 *  - Average gains function is evaluated over full range,
 *    top index, and bottom index
 *  - For the full range, the range is split in half and then
 *    confirmed against itself for the full range
 *  -
 *
 * Expected Results
 *
 *  - Returned values of the range split vs continuous compares equal
 *    from the same function (self comparison)
 *  - Top and bottom indices evaluate to 1
 *
 */
#include <algorithm>
#include <cmath>
#include <iostream>

#include <cmath>
#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <vector>
#include "renderutils/VirtualSources.h"
#include "coreutils/CoreDefines.h"

using namespace RenderUtils;

namespace {
class VirtualSourcesTreeTest {
public:
  VirtualSourcesTreeTest() { rendererVirtualSource_ = NULL; }

protected:
  virtual void SetUp() {
    int const gainCount = 8;
    int const thetaDivs = 128;
    float const phi = CoreUtils::kPI / 4.0f;

    int const n = (int)floor(static_cast<float>(thetaDivs) * std::sin(phi));

    rendererVirtualSource_ = new LongitudeVirtualSources();

    rendererVirtualSource_->fMaxThetaIndex = n - 1;
    rendererVirtualSource_->fDeltaTheta = 2 * CoreUtils::kPI / (float(n));
    rendererVirtualSource_->fPhi = phi;
    rendererVirtualSource_->fPhiIndex = 5;

    VirtualSourceTree *vst =
        new VirtualSourceTree(static_cast<size_t>(gainCount));
    rendererVirtualSource_->fVirtualSources = vst;

    std::vector<VirtualSource> vsv(static_cast<size_t>(n));

    for (int j = 0; j < n; j++) {
      float const theta = rendererVirtualSource_->fDeltaTheta * ((float)j);

      vsv[static_cast<size_t>(j)].fThetaIndex = j;
      vsv[static_cast<size_t>(j)].fTheta = theta;
      vsv[static_cast<size_t>(j)].fSpeakerGains.resize(
          static_cast<size_t>(gainCount), 0.0f);
    }

    rendererVirtualSource_->fVirtualSources->build(vsv.begin(), vsv.end());
  }

  virtual void TearDown() {
    if (rendererVirtualSource_) {
      if (rendererVirtualSource_->fVirtualSources) {
        delete rendererVirtualSource_->fVirtualSources;
      }

      delete rendererVirtualSource_;
    }
  }

  // Need to be protected as the base class implementation
  // needs to access these member variables
  //
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  LongitudeVirtualSources *rendererVirtualSource_;

private:
};
} // namespace

namespace {
class VirtualSourcesTreeTest_AverageGainsOverRangeAll_Test
    : public VirtualSourcesTreeTest {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
    TearDown();
  }
};
} // namespace
void VirtualSourcesTreeTest_AverageGainsOverRangeAll_Test::TestBody() {
  std::vector<float> tmp(
      rendererVirtualSource_->fVirtualSources->speakerGainCount(), 0.0f);
  int const one =
      rendererVirtualSource_->fVirtualSources->averageGainsOverRange(
          0, rendererVirtualSource_->fMaxThetaIndex, tmp);
  int two = rendererVirtualSource_->fVirtualSources->averageGainsOverRange(
      0, rendererVirtualSource_->fMaxThetaIndex / 2, tmp);

  two += rendererVirtualSource_->fVirtualSources->averageGainsOverRange(
      rendererVirtualSource_->fMaxThetaIndex / 2 + 1,
      rendererVirtualSource_->fMaxThetaIndex, tmp);

  CHECK((one) == (two));
}

namespace {
class VirtualSourcesTreeTest_AverageGainsOverRangeOneTop_Test
    : public VirtualSourcesTreeTest {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
    TearDown();
  }
};
} // namespace
void VirtualSourcesTreeTest_AverageGainsOverRangeOneTop_Test::TestBody() {
  std::vector<float> tmp(
      rendererVirtualSource_->fVirtualSources->speakerGainCount(), 0.0f);
  int const one =
      rendererVirtualSource_->fVirtualSources->averageGainsOverRange(
          rendererVirtualSource_->fMaxThetaIndex,
          rendererVirtualSource_->fMaxThetaIndex, tmp);

  CHECK((one) == (1));
}

namespace {
class VirtualSourcesTreeTest_AverageGainsOverRangeOneBottom_Test
    : public VirtualSourcesTreeTest {
public:
  void TestBody();
  void Run() {
    SetUp();
    TestBody();
    TearDown();
  }
};
} // namespace
void VirtualSourcesTreeTest_AverageGainsOverRangeOneBottom_Test::TestBody() {
  std::vector<float> tmp(
      rendererVirtualSource_->fVirtualSources->speakerGainCount(), 0.0f);
  int const one =
      rendererVirtualSource_->fVirtualSources->averageGainsOverRange(0, 0,
                                                                     tmp);

  CHECK((one) == (1));
}

// Every query range over trees of 1 to 70 sources with uneven gains, added onto
// a buffer that already holds gains: the count is the number of sources in the
// range, and the gains are the buffer plus the gains of those sources, within
// 1e-6 of the magnitudes summed.
namespace {
class VirtualSourceTree_AverageGainsOverRange_MatchesTheSourcesSum_Test {
public:
  void TestBody();
  void Run() { TestBody(); }
};
} // namespace
void VirtualSourceTree_AverageGainsOverRange_MatchesTheSourcesSum_Test::
    TestBody() {
  int const gainCount = 13;
  long mismatches = 0;
  double worst = 0.0;

  for (int n = 1; n <= 70; n++) {
    std::vector<VirtualSource> sources(static_cast<size_t>(n));
    for (int j = 0; j < n; j++) {
      sources[static_cast<size_t>(j)].fThetaIndex = j;
      sources[static_cast<size_t>(j)].fTheta = 0.1f * static_cast<float>(j);
      sources[static_cast<size_t>(j)].fSpeakerGains.resize(
          static_cast<size_t>(gainCount));
      for (int g = 0; g < gainCount; g++) {
        sources[static_cast<size_t>(j)].fSpeakerGains[static_cast<size_t>(g)] =
            std::sin(0.37f * static_cast<float>(j * gainCount + g + n)) / 3.0f;
      }
    }

    VirtualSourceTree tree(gainCount);
    tree.build(sources.begin(), sources.end());

    for (int low = -2; low <= n + 1; low++) {
      for (int high = low - 1; high <= n + 1; high++) {
        std::vector<float> gains(static_cast<size_t>(gainCount));
        for (int g = 0; g < gainCount; g++) {
          gains[static_cast<size_t>(g)] = 0.01f * static_cast<float>(g);
        }

        int const count =
            tree.averageGainsOverRange(low, high, gains);

        int const first = std::max(low, 0);
        int const last = std::min(high, n - 1);
        mismatches += (count != std::max(last - first + 1, 0));
        for (int g = 0; g < gainCount; g++) {
          double expected = 0.01 * g;
          double magnitude = std::fabs(expected);
          for (int j = first; j <= last; j++) {
            double const gain = sources[static_cast<size_t>(j)]
                                    .fSpeakerGains[static_cast<size_t>(g)];
            expected += gain;
            magnitude += std::fabs(gain);
          }

          double const error =
              std::fabs(double(gains[static_cast<size_t>(g)]) - expected);
          worst = std::max(worst, error / (magnitude + 1e-30));
          mismatches += (error > 1e-6 * magnitude);
        }
      }
    }
  }

  std::cout << "worst error relative to the magnitudes summed: " << worst
            << '\n';
  CHECK((0) == (mismatches));
}

TEST_CASE(
    "VirtualSourceTree_Test_VirtualSourcesTreeTest: AverageGainsOverRangeAll") {
  VirtualSourcesTreeTest_AverageGainsOverRangeAll_Test aTest;
  aTest.Run();
}
TEST_CASE("VirtualSourceTree_Test_VirtualSourcesTreeTest: "
          "AverageGainsOverRangeOneTop") {
  VirtualSourcesTreeTest_AverageGainsOverRangeOneTop_Test aTest;
  aTest.Run();
}
TEST_CASE("VirtualSourceTree_Test_VirtualSourcesTreeTest: "
          "AverageGainsOverRangeOneBottom") {
  VirtualSourcesTreeTest_AverageGainsOverRangeOneBottom_Test aTest;
  aTest.Run();
}

TEST_CASE("VirtualSourceTree_Test_VirtualSourceTree: "
          "AverageGainsOverRangeMatchesTheSourcesSum") {
  VirtualSourceTree_AverageGainsOverRange_MatchesTheSourcesSum_Test aTest;
  aTest.Run();
}

// No gains per source: the query counts the sources in range and adds nothing.
TEST_CASE("VirtualSourceTree_Test_VirtualSourceTree: "
          "AverageGainsOverRangeWithoutGains") {
  std::vector<VirtualSource> sources(3);

  for (std::size_t j = 0; j < sources.size(); j++) {
    sources[j].fThetaIndex = static_cast<int>(j);
  }

  VirtualSourceTree tree(0);
  tree.build(sources.begin(), sources.end());

  std::vector<float> gains;
  CHECK((2) == (tree.averageGainsOverRange(1, 2, gains)));
  CHECK((3) == (tree.averageGainsOverRange(0, 2, gains)));
}

// Theta indices with gaps: a range selects the sources by their theta index,
// not by their position in the list.
TEST_CASE("VirtualSourceTree_Test_VirtualSourceTree: "
          "AverageGainsOverRangeGappedThetaIndices") {
  std::vector<int> const thetas = {0, 2, 3, 7, 9};
  int const gainCount = 4;
  std::vector<VirtualSource> sources(thetas.size());

  for (std::size_t j = 0; j < thetas.size(); j++) {
    sources[j].fThetaIndex = thetas[j];
    sources[j].fTheta = 0.1f * static_cast<float>(thetas[j]);
    sources[j].fSpeakerGains.resize(static_cast<std::size_t>(gainCount));
    for (int g = 0; g < gainCount; g++) {
      sources[j].fSpeakerGains[static_cast<std::size_t>(g)] =
          0.25f * static_cast<float>(j + 1) * static_cast<float>(g + 1);
    }
  }

  VirtualSourceTree tree(static_cast<std::size_t>(gainCount));
  tree.build(sources.begin(), sources.end());

  long mismatches = 0;

  for (int low = -1; low <= 10; low++) {
    for (int high = low - 1; high <= 10; high++) {
      std::vector<float> gains(static_cast<std::size_t>(gainCount), 0.0f);
      std::vector<double> expected(static_cast<std::size_t>(gainCount), 0.0);
      int expectedCount = 0;

      for (std::size_t j = 0; j < thetas.size(); j++) {
        if (thetas[j] >= low && thetas[j] <= high) {
          expectedCount++;
          for (std::size_t g = 0; g < expected.size(); g++) {
            expected[g] += sources[j].fSpeakerGains[g];
          }
        }
      }

      int const count = tree.averageGainsOverRange(low, high, gains);
      mismatches += (count != expectedCount);

      for (std::size_t g = 0; g < expected.size(); g++) {
        mismatches += (std::fabs(double(gains[g]) - expected[g]) > 1e-6);
      }
    }
  }

  CHECK((0) == (mismatches));
}
