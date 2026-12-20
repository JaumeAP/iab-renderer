// IABRendererMT assigns each object and bed job to a fixed worker thread, so
// two renderers of the same thread count give bit-identical output for the
// same input, however the operating system schedules the threads.

#include <catch2/catch_message.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "common/IABElements.h"
#include "IABRendererAPI.h"
#include "renderutils/IRendererConfiguration.h"
#include "testcfg.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

uint32_t const kObjects = 40;
uint32_t const kBeds = 2;
uint32_t const kBedChannels = 10;
uint32_t const kFrameSamples = 2000;
uint32_t const kPansPerFrame = 8; // the sub-blocks of a 24 fps frame
uint32_t const kFrames = 4;

IABChannelIDType const kBed[kBedChannels] = {kIABChannelID_Left,
                                             kIABChannelID_Center,
                                             kIABChannelID_Right,
                                             kIABChannelID_LeftSideSurround,
                                             kIABChannelID_LeftRearSurround,
                                             kIABChannelID_RightRearSurround,
                                             kIABChannelID_RightSideSurround,
                                             kIABChannelID_LFE,
                                             kIABChannelID_LeftTopSurround,
                                             kIABChannelID_RightTopSurround};

// The parameter order is part of the existing interface.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
float Tone(uint32_t iFrame, uint32_t iSource, uint32_t iSample) {
  double const n = double(iFrame) * kFrameSamples + iSample;
  return static_cast<float>(0.03 * std::sin(n * (0.001 + 0.0007 * iSource)));
}

// The 24-bit PCM element of the tone of source iSource in frame iFrame
// (24-bit samples as the 3 MSBs of an int32).
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
IABAudioDataPCM *MakePCM(uint32_t iFrame, uint32_t iSource,
                         IABAudioDataIDType iAudioDataID) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  std::vector<int32_t> pcm(kFrameSamples);
  for (uint32_t s = 0; s < kFrameSamples; ++s) {
    pcm[s] = static_cast<int32_t>(Tone(iFrame, iSource, s) * 8388607.0f) * 256;
  }
  IABAudioDataPCM *element = new IABAudioDataPCM(
      kIABFrameRate_24FPS, kIABSampleRate_48000Hz, kIABBitDepth_24Bit);
  element->SetAudioDataID(iAudioDataID);
  CHECK((kIABNoError) ==
        (element->PackMonoSamplesToPCM(pcm.data(), kFrameSamples)));
  return element;
}

// One pan sub-block of moving object iObject (every 4th decorrelated, some with
// spread, snap and zone gains), at the sub-block iSub of frame iFrame.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
IABObjectSubBlock *MakePan(uint32_t iFrame, uint32_t iObject, uint32_t iSub) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  float const index = static_cast<float>(iObject);
  float const t = 0.01f * static_cast<float>(iFrame * kPansPerFrame + iSub);
  IABGain gain;
  gain.setIABGain(0.3f + 0.01f * index);
  CartesianPosInUnitCube point;
  point.setIABObjectPosition(std::fmod(0.07f * index + t, 1.0f),
                             std::fmod(0.11f * index + 0.5f * t, 1.0f),
                             static_cast<float>(iObject % 3) * 0.5f);
  IABObjectSnap snap = IABObjectSnap();
  snap.objectSnapPresent_ = iObject % 7 == 1 ? 1 : 0;
  snap.objectSnapTolerance_ = iObject % 7 == 1 ? 400 : 0;
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
  zones.objectZoneControl_ = iObject % 9 == 2 ? 1 : 0;
  for (int z = 0; z < 9 && iObject % 9 == 2; ++z) {
    zones.zoneGains_[z].setIABZoneGain(z % 2 == 0 ? 1.0f : 0.25f);
  }
  float const spreadValue = iObject % 5 == 3 ? 0.3f : 0.0f;
  IABObjectSpread spread;
  spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, spreadValue,
                            spreadValue, spreadValue);
  IABDecorCoeff decor = IABDecorCoeff();
  decor.decorCoefPrefix_ = iObject % 4 == 0 ? kIABDecorCoeffPrefix_MaxDecor
                                            : kIABDecorCoeffPrefix_NoDecor;
  IABObjectSubBlock *sub = new IABObjectSubBlock();
  sub->SetPanInfoExists(1);
  sub->SetObjectGain(gain);
  sub->SetObjectPositionFromUnitCube(point);
  sub->SetObjectSnap(snap);
  sub->SetObjectZoneGains9(zones);
  sub->SetObjectSpread(spread);
  sub->SetDecorCoef(decor);
  return sub;
}

// A 24 fps frame of kBeds beds and kObjects objects, each with its own metadata
// ID and its own PCM audio element.
IABFrameInterface *MakeFrame(uint32_t iFrame) {
  std::vector<IABElement *> elements;
  IABAudioDataIDType nextId = 1;
  uint32_t source = 0;
  for (uint32_t b = 0; b < kBeds; ++b) {
    IABBedDefinition *bed = new IABBedDefinition(kIABFrameRate_24FPS);
    bed->SetMetadataID(static_cast<IABMetadataIDType>(1 + b));
    bed->SetConditionalBed(0);
    std::vector<IABChannel *> channels;
    for (uint32_t c = 0; c < kBedChannels; ++c) {
      IABChannel *channel = new IABChannel();
      IABGain unity;
      unity.setIABGain(1.0f);
      channel->SetChannelID(kBed[c]);
      channel->SetAudioDataID(nextId);
      channel->SetChannelGain(unity);
      channel->SetDecorInfoExists(0);
      channels.push_back(channel);
      elements.push_back(MakePCM(iFrame, source++, nextId++));
    }
    bed->SetBedChannels(channels);
    elements.push_back(bed);
  }
  for (uint32_t j = 0; j < kObjects; ++j) {
    IABObjectDefinition *object = new IABObjectDefinition(kIABFrameRate_24FPS);
    object->SetMetadataID(static_cast<IABMetadataIDType>(1 + kBeds + j));
    object->SetAudioDataID(nextId);
    object->SetConditionalObject(0);
    std::vector<IABObjectSubBlock *> subs;
    subs.reserve(kPansPerFrame);
    for (uint32_t s = 0; s < kPansPerFrame; ++s) {
      subs.push_back(MakePan(iFrame, j, s));
    }
    object->SetPanSubBlocks(subs);
    elements.push_back(MakePCM(iFrame, source++, nextId++));
    elements.push_back(object);
  }
  IABFrameInterface *frame = IABFrameInterface::Create(nullptr);
  frame->SetSampleRate(kIABSampleRate_48000Hz);
  frame->SetFrameRate(kIABFrameRate_24FPS);
  frame->SetMaxRendered(
      static_cast<IABMaxRenderedRangeType>(kBeds * kBedChannels + kObjects));
  CHECK((kIABNoError) == (frame->SetSubElements(elements)));
  return frame;
}

// Renders kFrames PCM frames with a renderer of iThreads worker threads;
// returns every output sample.
std::vector<float> Render(uint32_t iThreads) {
  std::unique_ptr<RenderUtils::IRendererConfiguration> config(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
  std::unique_ptr<IABRendererMTInterface,
                  decltype(&IABRendererMTInterface::Delete)>
      renderer(IABRendererMTInterface::Create(*config, iThreads),
               &IABRendererMTInterface::Delete);
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(kFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  std::vector<float> result;
  for (uint32_t f = 0; f < kFrames; ++f) {
    IABFrameInterface *frame = MakeFrame(f);
    REQUIRE((kIABNoError) ==
            (renderer->RenderIABFrame(*frame, pointers.data(), outputs,
                                      kFrameSamples)));
    IABFrameInterface::Delete(frame);
    for (uint32_t c = 0; c < outputs; ++c) {
      result.insert(result.end(), buffers[c].begin(), buffers[c].end());
    }
  }
  return result;
}

bool BitIdentical(std::vector<float> const &iA, std::vector<float> const &iB) {
  return iA.size() == iB.size() &&
         std::memcmp(iA.data(), iB.data(), iA.size() * sizeof(float)) == 0;
}

TEST_CASE("IABRendererMTDeterminism.SameThreadCountIsBitIdentical") {
  for (uint32_t const threads : {1u, 2u, 3u, 4u, 6u, 8u}) {
    auto const first = Render(threads);
    double energy = 0;
    for (float const v : first) {
      energy += double(v) * v;
    }
    CHECK((energy) > (0.0));
    for (int run = 0; run < 5; ++run) {
      INFO("threads " << threads << " run " << run);
      CHECK(BitIdentical(first, Render(threads)));
    }
  }
}

// Negative control: the comparison sees a difference of one bit.
TEST_CASE("IABRendererMTDeterminism.ComparisonSeesOneBit") {
  auto const first = Render(2);
  auto changed = first;
  uint32_t bits = 0;
  std::memcpy(&bits, &changed[changed.size() / 2], sizeof(bits));
  bits ^= 1u;
  std::memcpy(&changed[changed.size() / 2], &bits, sizeof(bits));
  CHECK_FALSE(BitIdentical(first, changed));
  CHECK(BitIdentical(first, first));
}

} // namespace
