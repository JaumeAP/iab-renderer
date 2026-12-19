// IABRendererMT renders each frame with that frame's parameters. A renderer
// that rendered a 24 fps frame and then a 48 fps frame gives the 48 fps frame
// the same samples as a fresh renderer that renders only that frame.

#include <cmath>
#include <cstdint>
#include <cstddef>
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

IABChannelIDType const kBed[10] = {kIABChannelID_Left,
                                   kIABChannelID_Center,
                                   kIABChannelID_Right,
                                   kIABChannelID_LeftSideSurround,
                                   kIABChannelID_LeftRearSurround,
                                   kIABChannelID_RightRearSurround,
                                   kIABChannelID_RightSideSurround,
                                   kIABChannelID_LFE,
                                   kIABChannelID_LeftTopSurround,
                                   kIABChannelID_RightTopSurround};

// One object at a fixed position and gain, with no spread, snap or
// decorrelation.
void FillSubBlock(IABObjectSubBlock &oSub) {
  IABGain gain;
  gain.setIABGain(0.5f);
  CartesianPosInUnitCube point;
  point.setIABObjectPosition(0.3f, 0.6f, 0.0f);
  IABObjectSnap const snap = IABObjectSnap();
  IABObjectZoneGain9 const zones = IABObjectZoneGain9();
  IABObjectSpread spread;
  spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f, 0.0f, 0.0f);
  IABDecorCoeff const decor = IABDecorCoeff();
  oSub.SetPanInfoExists(1);
  oSub.SetObjectGain(gain);
  oSub.SetObjectPositionFromUnitCube(point);
  oSub.SetObjectSnap(snap);
  oSub.SetObjectZoneGains9(zones);
  oSub.SetObjectSpread(spread);
  oSub.SetDecorCoef(decor);
}

// A 24-bit PCM element of iFrameSamples samples, a tone when iTone, else
// silence (24-bit samples as the 3 MSBs of an int32).
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
IABAudioDataPCM *MakePCM(IABFrameRateType iFrameRate,
                         IABAudioDataIDType iAudioDataID,
                         uint32_t iFrameSamples, bool iTone) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  std::vector<int32_t> pcm(iFrameSamples, 0);
  for (uint32_t s = 0; s < iFrameSamples && iTone; ++s) {
    float const sample = static_cast<float>(0.1 * std::sin(0.001 * s));
    pcm[s] = static_cast<int32_t>(sample * 8388607.0f) * 256;
  }
  IABAudioDataPCM *element = new IABAudioDataPCM(
      iFrameRate, kIABSampleRate_48000Hz, kIABBitDepth_24Bit);
  element->SetAudioDataID(iAudioDataID);
  CHECK((kIABNoError) ==
        (element->PackMonoSamplesToPCM(pcm.data(), iFrameSamples)));
  return element;
}

// The renderer keeps a reference to its configuration, so the caller keeps the
// configuration alive for as long as the renderer exists.
std::unique_ptr<RenderUtils::IRendererConfiguration> LoadConfig() {
  return std::unique_ptr<RenderUtils::IRendererConfiguration>(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
}

std::unique_ptr<IABRendererMTInterface, void (*)(IABRendererMTInterface *)>
MakeRenderer(RenderUtils::IRendererConfiguration &config) {
  return {IABRendererMTInterface::Create(config, 1),
          &IABRendererMTInterface::Delete};
}

// Renders one 48 kHz frame at the given frame rate and appends every output
// channel to output.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
void RenderFrame(IABRendererMTInterface &iRenderer, IABFrameRateType iFrameRate,
                 uint32_t iFrameSamples, uint32_t iSubBlocks,
                 std::vector<float> &outputBuffer) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  uint32_t const outputs = iRenderer.GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(iFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }

  IABObjectDefinition *object = new IABObjectDefinition(iFrameRate);
  object->SetMetadataID(2);
  object->SetAudioDataID(1);
  object->SetConditionalObject(0);
  std::vector<IABObjectSubBlock *> subs;
  for (uint32_t s = 0; s < iSubBlocks; ++s) {
    IABObjectSubBlock *sub = new IABObjectSubBlock();
    FillSubBlock(*sub);
    subs.push_back(sub);
  }
  object->SetPanSubBlocks(subs);

  IABFrameInterface *frame = IABFrameInterface::Create(NULL);
  frame->SetSampleRate(kIABSampleRate_48000Hz);
  frame->SetFrameRate(iFrameRate);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(11));
  // A silent bed of ten channels, as the other frame tests use.
  IABBedDefinition *bed = new IABBedDefinition(iFrameRate);
  bed->SetMetadataID(1);
  bed->SetConditionalBed(0);
  std::vector<IABChannel *> channels;
  // Audio elements first, then the definitions, as the other frame tests build
  // them.
  std::vector<IABElement *> elements = {
      MakePCM(iFrameRate, 1, iFrameSamples, true)};
  for (uint32_t c = 0; c < 10; ++c) {
    elements.push_back(MakePCM(iFrameRate,
                               static_cast<IABAudioDataIDType>(2 + c),
                               iFrameSamples, false));
    IABChannel *channel = new IABChannel();
    IABGain unity;
    unity.setIABGain(1.0f);
    channel->SetChannelID(kBed[c]);
    channel->SetAudioDataID(static_cast<IABAudioDataIDType>(2 + c));
    channel->SetChannelGain(unity);
    channel->SetDecorInfoExists(0);
    channels.push_back(channel);
  }
  bed->SetBedChannels(channels);
  elements.push_back(object);
  elements.push_back(bed);
  CHECK((kIABNoError) == (frame->SetSubElements(elements)));
  CHECK((kIABNoError) ==
        (iRenderer.RenderIABFrame(
            *frame, pointers.data(),
            static_cast<IABRenderedOutputChannelCountType>(outputs),
            iFrameSamples)));
  IABFrameInterface::Delete(frame);

  for (uint32_t c = 0; c < outputs; ++c) {
    outputBuffer.insert(outputBuffer.end(), buffers[c].begin(),
                        buffers[c].end());
  }
}

TEST_CASE("IABRendererMTFrameParams.SecondFrameAt48fpsMatchesFreshRenderer") {
  std::vector<float> reused, fresh;
  {
    auto config = LoadConfig();
    auto renderer = MakeRenderer(*config);
    std::vector<float> first;
    RenderFrame(*renderer, kIABFrameRate_24FPS, 2000, 8, first);
    RenderFrame(*renderer, kIABFrameRate_48FPS, 1000, 4, reused);
  }
  {
    auto config = LoadConfig();
    auto renderer = MakeRenderer(*config);
    RenderFrame(*renderer, kIABFrameRate_48FPS, 1000, 4, fresh);
  }
  REQUIRE((fresh.size()) == (reused.size()));
  double energy = 0;
  std::size_t bad = 0;
  for (std::size_t i = 0; i < fresh.size(); ++i) {
    energy += double(fresh[i]) * fresh[i];
    if (std::fabs(reused[i] - fresh[i]) > 1e-6f) {
      ++bad;
    }
  }
  CHECK((0u) == (bad));
  CHECK((energy) > (0.0));
}

} // namespace
