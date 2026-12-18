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

// A setter that receives a nullptr must reject the whole list and leave the
// current list untouched, so the element is still consistent afterwards.

#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "IABElementsAPI.h"
#include "IABDataTypes.h"
#include "IABErrors.h"
#include "common/IABElements.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

TEST_CASE("IABSetterAtomicity.SetBedChannelsRejectedKeepsCurrentChannels") {
  IABBedDefinitionInterface *bed =
      IABBedDefinitionInterface::Create(kIABFrameRate_24FPS);
  IABChannel *current = new IABChannel();
  REQUIRE((kIABNoError) == (bed->SetBedChannels({current})));

  CHECK((kIABBadArgumentsError) == (bed->SetBedChannels({nullptr})));

  IABChannelCountType count = 0;
  bed->GetChannelCount(count);
  CHECK((1) == (count));
  std::vector<IABChannel *> channels;
  bed->GetBedChannels(channels);
  REQUIRE((1u) == (channels.size()));
  CHECK((current) == (channels[0]));

  IABBedDefinitionInterface::Delete(bed);
}

TEST_CASE("IABSetterAtomicity.SetPanSubBlocksRejectedKeepsCurrentSubBlocks") {
  IABObjectDefinitionInterface *object =
      IABObjectDefinitionInterface::Create(kIABFrameRate_24FPS);
  IABObjectSubBlock *current = new IABObjectSubBlock();
  REQUIRE((kIABNoError) == (object->SetPanSubBlocks({current})));

  CHECK((kIABBadArgumentsError) == (object->SetPanSubBlocks({nullptr})));

  std::vector<IABObjectSubBlock *> subBlocks;
  object->GetPanSubBlocks(subBlocks);
  REQUIRE((1u) == (subBlocks.size()));
  CHECK((current) == (subBlocks[0]));

  IABObjectDefinitionInterface::Delete(object);
}

TEST_CASE("IABSetterAtomicity.SetBedChannelsPassedBackKeepsChannelsAlive") {
  IABBedDefinitionInterface *bed =
      IABBedDefinitionInterface::Create(kIABFrameRate_24FPS);
  IABChannel *current = new IABChannel();
  REQUIRE((kIABNoError) == (bed->SetBedChannels({current})));

  std::vector<IABChannel *> channels;
  bed->GetBedChannels(channels);
  CHECK((kIABNoError) == (bed->SetBedChannels(channels)));

  std::vector<IABChannel *> after;
  bed->GetBedChannels(after);
  REQUIRE((1u) == (after.size()));
  CHECK((current) == (after[0]));

  IABBedDefinitionInterface::Delete(bed);
}

TEST_CASE("IABSetterAtomicity.SetRemapCoeffArrayNullptrIsRejected") {
  IABBedRemapSubBlockInterface *subBlock =
      IABBedRemapSubBlockInterface::Create(1, 2);
  CHECK((kIABBadArgumentsError) == (subBlock->SetRemapCoeffArray({nullptr})));
  IABBedRemapSubBlockInterface::Delete(subBlock);
}

} // namespace
