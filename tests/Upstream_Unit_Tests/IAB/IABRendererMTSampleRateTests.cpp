// IABRendererMT at 96 kHz: the gain smoothing takes the same time (10 ms)
// whether the frame is rendered to 48 kHz or at 96 kHz. The ramp of a gain
// change is capped at 1/480 of the range per sample at 48 kHz and at half of
// that at 96 kHz (twice the samples).
//
// Hand calculation, 24 fps, one object of constant input 1.0 whose gain goes
// from 0 (frame 1) to 1 (frame 2) at a speaker position, so one channel has
// the target gain T = 1. A sub-block is 500 samples at 96 kHz (250 at 48 kHz).
// The step to T is T / sub-block samples: 0.002 at 96 kHz, above the capped
// 96 kHz slope (1/480 / 2 = 0.00104) and below the 48 kHz one (1/480 =
// 0.00208); at 48 kHz it is 0.004, above the cap. So both renders are capped to
// a ramp of 960 (96 kHz) or 480 (48 kHz) samples, that goes on past the
// sub-block. The first gain of a ramp is one step past the start, so sample k
// carries (k + 1) / 960 or (k + 1) / 480: the last sample of the first
// sub-block (500 or 250 samples) has reached 500 / 960 = 250 / 480 = 0.5208 T,
// where a 96 kHz render with the 48 kHz cap would have reached T.

#include <catch2/matchers/catch_matchers.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "common/IABElements.h"
#include "IABRendererAPI.h"
#include "renderutils/IRendererConfiguration.h"
#include "testcfg.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

// A frame of one object at the front left speaker position (0, 0, 0) of gain
// iGain, with a constant input of (almost) 1.0 as a 24-bit PCM element of
// iSamples samples (the frame's own sample count), 8 pan sub-blocks.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
IABFrameInterface *MakeFrame(IABSampleRateType iSampleRate,
                             IABFrameRateType iFrameRate, uint32_t iSamples,
                             float iGain) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  // 24-bit samples as the 3 MSBs of an int32: 8388607 / 8388608 of full scale
  std::vector<int32_t> const pcm(iSamples, 8388607 * 256);
  IABAudioDataPCM *audio =
      new IABAudioDataPCM(iFrameRate, iSampleRate, kIABBitDepth_24Bit);
  audio->SetAudioDataID(1);
  CHECK((kIABNoError) == (audio->PackMonoSamplesToPCM(pcm.data(), iSamples)));

  IABObjectDefinition *object = new IABObjectDefinition(iFrameRate);
  object->SetMetadataID(1);
  object->SetAudioDataID(1);
  object->SetConditionalObject(0);
  std::vector<IABObjectSubBlock *> subs;
  for (uint32_t s = 0; s < 8; ++s) {
    IABGain gain;
    gain.setIABGain(iGain);
    CartesianPosInUnitCube point;
    point.setIABObjectPosition(0.0f, 0.0f, 0.0f);
    IABObjectSpread spread;
    spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f, 0.0f,
                              0.0f);
    IABObjectSubBlock *sub = new IABObjectSubBlock();
    sub->SetPanInfoExists(1);
    sub->SetObjectGain(gain);
    sub->SetObjectPositionFromUnitCube(point);
    sub->SetObjectSnap(IABObjectSnap());
    sub->SetObjectZoneGains9(IABObjectZoneGain9());
    sub->SetObjectSpread(spread);
    sub->SetDecorCoef(IABDecorCoeff());
    subs.push_back(sub);
  }
  object->SetPanSubBlocks(subs);

  std::vector<IABElement *> const elements = {audio, object};
  IABFrameInterface *frame = IABFrameInterface::Create(nullptr);
  frame->SetSampleRate(iSampleRate);
  frame->SetFrameRate(iFrameRate);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(1));
  CHECK((kIABNoError) == (frame->SetSubElements(elements)));
  return frame;
}

// The renderer keeps a reference to its configuration, so the caller keeps the
// configuration alive for as long as the renderer exists.
std::unique_ptr<RenderUtils::IRendererConfiguration> LoadConfig() {
  return std::unique_ptr<RenderUtils::IRendererConfiguration>(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
}

// Renders a silent-gain frame then a unity-gain frame of one object at the
// front left speaker position, 24 fps, at 96 kHz (iRender96k) or at 48 kHz.
// Returns the ratio, on the output channel of the largest final gain, of the
// last sample of the first sub-block of frame 2 to the last sample of the
// frame.
float FirstSubBlockEndRatio(bool iRender96k, float &oFinalGain) {
  auto config = LoadConfig();
  IABRendererMTInterface *renderer =
      IABRendererMTInterface::Create(*config, 1, !iRender96k);
  uint32_t const samples = iRender96k ? 4000 : 2000;
  uint32_t const subBlock = samples / 8;
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs, std::vector<float>(samples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }

  for (uint32_t f = 0; f < 2; ++f) {
    IABFrameInterface *frame =
        MakeFrame(iRender96k ? kIABSampleRate_96000Hz : kIABSampleRate_48000Hz,
                  kIABFrameRate_24FPS, samples, f == 0 ? 0.0f : 1.0f);
    REQUIRE((kIABNoError) == (renderer->RenderIABFrame(*frame, pointers.data(),
                                                       outputs, samples)));
    IABFrameInterface::Delete(frame);
  }

  uint32_t loudest = 0;
  for (uint32_t c = 1; c < outputs; ++c) {
    if (buffers[c][samples - 1] > buffers[loudest][samples - 1]) {
      loudest = c;
    }
  }
  oFinalGain = buffers[loudest][samples - 1];
  float const first = buffers[loudest][subBlock - 1];
  IABRendererMTInterface::Delete(renderer);
  return first / oFinalGain;
}

TEST_CASE("IABRendererMTSampleRate.RampAt48kOutput") {
  float finalGain = 0.0f;
  float const ratio = FirstSubBlockEndRatio(false, finalGain);
  // A speaker position has unit gain on its channel.
  CHECK_THAT(finalGain, Catch::Matchers::WithinAbs(1.0, 0.02));
  CHECK_THAT(ratio, Catch::Matchers::WithinAbs(250.0 / 480.0, 0.005));
}

TEST_CASE("IABRendererMTSampleRate.RampAt96kOutput") {
  float finalGain = 0.0f;
  float const ratio = FirstSubBlockEndRatio(true, finalGain);
  CHECK_THAT(finalGain, Catch::Matchers::WithinAbs(1.0, 0.02));
  // The ramp is twice as long in samples: the same fraction of the change is
  // done after the sub-block, not all of it.
  CHECK_THAT(ratio, Catch::Matchers::WithinAbs(500.0 / 960.0, 0.005));
  // Negative control: with the 48 kHz cap the 500 samples would have reached
  // the whole change (500 / 480 > 1).
  CHECK((ratio) < (0.9f));
}

// The error of rendering a 96 kHz PCM frame of iFrameRate at 96 kHz output.
iabError RenderAt96k(IABFrameRateType iFrameRate, uint32_t iFrameSamples,
                     double &oEnergy) {
  auto config = LoadConfig();
  IABRendererMTInterface *renderer =
      IABRendererMTInterface::Create(*config, 2, false);
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(iFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  IABFrameInterface *frame =
      MakeFrame(kIABSampleRate_96000Hz, iFrameRate, iFrameSamples, 1.0f);
  iabError const error =
      renderer->RenderIABFrame(*frame, pointers.data(), outputs, iFrameSamples);
  IABFrameInterface::Delete(frame);
  oEnergy = 0;
  for (auto const &channel : buffers) {
    for (float const v : channel) {
      oEnergy += double(v) * v;
    }
  }
  IABRendererMTInterface::Delete(renderer);
  return error;
}

// 25 fps and 30 fps are supported at 96 kHz: 3840 and 3200 samples a frame,
// each with sound in the output (a unit gain object at a speaker, input 1.0,
// gives about 1 on every sample of one channel: energy about the sample count).
TEST_CASE("IABRendererMTSampleRate.25And30FpsAt96k") {
  double energy = 0;
  CHECK((kIABNoError) == (RenderAt96k(kIABFrameRate_25FPS, 3840, energy)));
  CHECK_THAT(energy, Catch::Matchers::WithinRel(3840.0, 0.1));
  CHECK((kIABNoError) == (RenderAt96k(kIABFrameRate_30FPS, 3200, energy)));
  CHECK_THAT(energy, Catch::Matchers::WithinRel(3200.0, 0.1));
}

// Negative control: a frame rate that stays unsupported at 96 kHz is refused.
TEST_CASE("IABRendererMTSampleRate.50FpsAt96kIsRefused") {
  double energy = 0;
  CHECK((kIABRendererUnsupportedFrameRateError) ==
        (RenderAt96k(kIABFrameRate_50FPS, 1920, energy)));
  CHECK((energy) == (0.0));
}

// The two-argument Create renders a 96 kHz frame to 48 kHz output, as the
// three-argument one with true: the renderer expects half the samples of the
// frame, so a PCM element with the 96 kHz sample count does not fit, where the
// renderer that renders at 96 kHz takes it.
TEST_CASE("IABRendererMTSampleRate.TwoArgumentCreateRendersTo48k") {
  auto config = LoadConfig();
  IABRendererMTInterface *renderer = IABRendererMTInterface::Create(*config, 1);
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs, std::vector<float>(2000));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  IABFrameInterface *frame =
      MakeFrame(kIABSampleRate_96000Hz, kIABFrameRate_24FPS, 4000, 1.0f);
  CHECK((kIABRendererSampleCountMismatchError) ==
        (renderer->RenderIABFrame(*frame, pointers.data(), outputs, 2000)));
  // The 96 kHz output size is refused by this renderer.
  CHECK((kIABBadArgumentsError) ==
        (renderer->RenderIABFrame(*frame, pointers.data(), outputs, 4000)));
  IABFrameInterface::Delete(frame);
  IABRendererMTInterface::Delete(renderer);
  double energy = 0;
  CHECK((kIABNoError) == (RenderAt96k(kIABFrameRate_24FPS, 4000, energy)));
}

} // namespace
