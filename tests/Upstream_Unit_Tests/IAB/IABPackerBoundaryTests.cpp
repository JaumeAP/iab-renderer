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

// IABPacker::UpdateAudioSamples reports an encode failure or a missing audio
// source as an error; IABPacker::UpdateObjectMetaData writes the pan data of
// every sub-block (8 at 24 fps) and forces pan info on for sub-block 0.

#include <cstdint>
#include <catch2/catch_message.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <map>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "IABPackerAPI.h"
#include "IABDataTypes.h"
#include "IABErrors.h"
#include "IABElementsAPI.h"
#include "common/IABElements.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

struct PackerDeleter {
  void operator()(IABPackerInterface *iPacker) const {
    IABPackerInterface::Delete(iPacker);
  }
};

std::unique_ptr<IABPackerInterface, PackerDeleter> MakePacker() {
  std::unique_ptr<IABPackerInterface, PackerDeleter> packer(
      IABPackerInterface::Create());
  REQUIRE(packer->SetFrameRate(kIABFrameRate_24FPS) == kIABNoError);
  REQUIRE(packer->SetSampleRate(kIABSampleRate_48000Hz) == kIABNoError);
  return packer;
}

TEST_CASE("IABPackerBoundary.UpdateAudioSamplesEncodeFailureIsReported") {
  auto packer = MakePacker();
  REQUIRE(packer->AddDLCElements({1}) == kIABNoError);

  // A null sample buffer makes the DLC encoder refuse the block.
  std::map<IABAudioDataIDType, int32_t *> sources;
  sources[1] = nullptr;
  REQUIRE(packer->UpdateAudioSamples(sources) == kIABBadArgumentsError);
}

TEST_CASE("IABPackerBoundary.UpdateAudioSamplesMissingSourceIsReported") {
  auto packer = MakePacker();
  REQUIRE(packer->AddDLCElements({1, 2}) == kIABNoError);

  // 24 fps at 48 kHz is 2000 samples per frame. Audio ID 2 has no source.
  std::vector<int32_t> samples(2000, 0);
  std::map<IABAudioDataIDType, int32_t *> sources;
  sources[1] = samples.data();
  REQUIRE(packer->UpdateAudioSamples(sources) == kIABBadArgumentsError);
}

TEST_CASE("IABPackerBoundary.UpdateAudioSamplesAllSourcesPresentIsNoError") {
  auto packer = MakePacker();
  REQUIRE(packer->AddDLCElements({1, 2}) == kIABNoError);

  std::vector<int32_t> samples(2000, 0);
  std::map<IABAudioDataIDType, int32_t *> sources;
  sources[1] = samples.data();
  sources[2] = samples.data();
  REQUIRE(packer->UpdateAudioSamples(sources) == kIABNoError);
}

TEST_CASE("IABPackerBoundary.UpdateObjectMetaDataWritesEverySubBlock") {
  auto packer = MakePacker();
  IABObjectDefinitionInterface *objectInterface = nullptr;
  REQUIRE(packer->AddObjectDefinition(7, 1, objectInterface) == kIABNoError);

  // Sub-block i gets gain (i + 1) / 16, except sub-block 3 which has no pan
  // info and must keep its gain of 1.0. Sub-block 0 asks for no pan info but
  // is forced to 1.
  std::vector<IABObjectPanningParameters> params(8);
  for (uint32_t i = 0; i < 8; i++) {
    params[i].panInfoExists_ = (i == 3 || i == 0) ? 0 : 1;
    params[i].position_.setIABObjectPosition(0.0f, 0.0f, 0.0f);
    params[i].spread_.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f,
                                         0.0f, 0.0f);
    params[i].objectGain_.setIABGain(static_cast<float>(i + 1) / 16.0f);
  }
  REQUIRE(packer->UpdateObjectMetaData(7, params) == kIABNoError);

  IABObjectDefinition *object =
      dynamic_cast<IABObjectDefinition *>(objectInterface);
  REQUIRE(object != nullptr);
  std::vector<IABObjectSubBlock *> subBlocks;
  object->GetPanSubBlocks(subBlocks);
  REQUIRE(subBlocks.size() == 8);

  for (uint32_t i = 0; i < 8; i++) {
    uint1_t panInfoExists = 0;
    subBlocks[i]->GetPanInfoExists(panInfoExists);
    IABGain gain;
    subBlocks[i]->GetObjectGain(gain);
    INFO("sub-block " << i);
    if (i == 3) {
      REQUIRE(panInfoExists == 0);
      REQUIRE_THAT(gain.getIABGain(), Catch::Matchers::WithinAbs(1.0, 1e-6));
    } else {
      REQUIRE(panInfoExists == 1);
      REQUIRE_THAT(gain.getIABGain(),
                   Catch::Matchers::WithinAbs((i + 1) / 16.0, 1e-6));
    }
  }
}

} // namespace
