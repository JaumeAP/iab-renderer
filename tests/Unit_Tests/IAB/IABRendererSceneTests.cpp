// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for what a rendered object scene does, on the single-thread
// renderer (IABRenderer) and on the multi-thread one (IABRendererMT):
//  - object snap: a tolerance as large as it gets moves an object onto the
//    nearest speaker only, a small tolerance leaves an object that is farther
//    than it where VBAP puts it;
//  - bed remap: the remapped channel is the sum of the source channels, each
//    scaled by its bed channel gain and by its remap coefficient;
//  - decorrelation: the decorrelated object has the same energy in each output
//    channel on both renderers, so a renderer that mixes up its decorrelation
//    buffers differs from the other.

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "IABRendererAPI.h"
#include "common/IABElements.h"
#include "renderutils/IRendererConfiguration.h"
#include "selfcheck_format.h"
#include "testcfg.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

uint32_t const kSubBlocks = 8;
uint32_t const kFrameSamples = 2000;

struct Scene {
  float x = 0.3f, y = 0.6f, z = 0.0f;
  bool snap = false;
  uint16_t snapTolerance = 0;
  bool decorrelate = false;
};

float Sample(uint32_t iSample) {
  return static_cast<float>(0.5 * std::sin(0.05 * iSample));
}

// A 48 kHz, 24 fps, 24-bit PCM element of the given samples (24-bit samples
// as the 3 MSBs of an int32).
IABAudioDataPCM *MakePCM(IABAudioDataIDType iAudioDataID,
                         std::vector<float> const &iSamples) {
  std::vector<int32_t> pcm(iSamples.size());
  for (std::size_t s = 0; s < iSamples.size(); ++s) {
    pcm[s] = static_cast<int32_t>(iSamples[s] * 8388607.0f) * 256;
  }
  IABAudioDataPCM *element = new IABAudioDataPCM(
      kIABFrameRate_24FPS, kIABSampleRate_48000Hz, kIABBitDepth_24Bit);
  element->SetAudioDataID(iAudioDataID);
  CHECK((kIABNoError) == (element->PackMonoSamplesToPCM(
                             pcm.data(), static_cast<uint32_t>(pcm.size()))));
  return element;
}

IABFrameInterface *BuildFrame(Scene const &iScene) {
  std::vector<float> audio(kFrameSamples);
  for (uint32_t s = 0; s < kFrameSamples; ++s) {
    audio[s] = Sample(s);
  }
  IABAudioDataPCM *data = MakePCM(1, audio);

  IABObjectDefinition *object = new IABObjectDefinition(kIABFrameRate_24FPS);
  object->SetMetadataID(2);
  object->SetAudioDataID(1);
  object->SetConditionalObject(0);
  std::vector<IABObjectSubBlock *> subs;
  for (uint32_t s = 0; s < kSubBlocks; ++s) {
    IABObjectSubBlock *sub = new IABObjectSubBlock();
    IABGain gain;
    gain.setIABGain(1.0f);
    CartesianPosInUnitCube point;
    point.setIABObjectPosition(iScene.x, iScene.y, iScene.z);
    IABObjectSnap snap = IABObjectSnap();
    snap.objectSnapPresent_ = iScene.snap ? 1 : 0;
    snap.objectSnapTolExists_ = iScene.snap ? 1 : 0;
    snap.objectSnapTolerance_ = iScene.snapTolerance;
    IABObjectZoneGain9 const zones = IABObjectZoneGain9();
    IABObjectSpread spread;
    spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f, 0.0f,
                              0.0f);
    IABDecorCoeff decor = IABDecorCoeff();
    if (iScene.decorrelate) {
      decor.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    }
    sub->SetPanInfoExists(1);
    sub->SetObjectGain(gain);
    sub->SetObjectPositionFromUnitCube(point);
    sub->SetObjectSnap(snap);
    sub->SetObjectZoneGains9(zones);
    sub->SetObjectSpread(spread);
    sub->SetDecorCoef(decor);
    subs.push_back(sub);
  }
  object->SetPanSubBlocks(subs);

  IABFrameInterface *frame = IABFrameInterface::Create(NULL);
  frame->SetSampleRate(kIABSampleRate_48000Hz);
  frame->SetFrameRate(kIABFrameRate_24FPS);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(1));
  std::vector<IABElement *> const elements = {data, object};
  CHECK((kIABNoError) == (frame->SetSubElements(elements)));
  return frame;
}

// A bed of two source channels (left and right, own gains) remapped to the
// centre channel with one coefficient per source.
float const kLeftGain = 0.5f, kRightGain = 0.8f;
float const kLeftCoeff = 0.5f, kRightCoeff = 0.25f;

float LeftSample(uint32_t iSample) { return Sample(iSample); }
float RightSample(uint32_t iSample) { return Sample(2 * iSample + 7); }

IABFrameInterface *
BuildRemapFrame(IABChannelIDType iDestination = kIABChannelID_Center,
                float iGainFactor = 1.0f, bool iSilentRight = false) {
  std::vector<float> left(kFrameSamples), right(kFrameSamples);
  for (uint32_t s = 0; s < kFrameSamples; ++s) {
    left[s] = LeftSample(s);
    right[s] = RightSample(s);
  }
  IABAudioDataPCM *leftData = MakePCM(10, left);
  IABAudioDataPCM *rightData = MakePCM(11, right);

  IABBedDefinition *bed = new IABBedDefinition(kIABFrameRate_24FPS);
  bed->SetMetadataID(1);
  bed->SetConditionalBed(0);
  std::vector<IABChannel *> channels;
  IABChannelIDType const ids[2] = {kIABChannelID_Left, kIABChannelID_Right};
  float const gains[2] = {kLeftGain * iGainFactor, kRightGain * iGainFactor};
  for (uint32_t c = 0; c < 2; ++c) {
    IABChannel *channel = new IABChannel();
    IABGain gain;
    gain.setIABGain(gains[c]);
    channel->SetChannelID(ids[c]);
    channel->SetAudioDataID(
        iSilentRight && c == 1 ? 0 : static_cast<IABAudioDataIDType>(10 + c));
    channel->SetChannelGain(gain);
    channel->SetDecorInfoExists(0);
    channels.push_back(channel);
  }
  bed->SetBedChannels(channels);

  IABBedRemap *remap = new IABBedRemap(1, 2, kIABFrameRate_24FPS);
  remap->SetMetadataID(3);
  remap->SetRemapUseCase(kIABUseCase_Always);
  std::vector<IABBedRemapSubBlock *> blocks;
  for (uint32_t b = 0; b < kSubBlocks; ++b) {
    IABBedRemapSubBlock *block = new IABBedRemapSubBlock(1, 2);
    block->SetRemapInfoExists(1);
    IABRemapCoeff *coeff = new IABRemapCoeff();
    coeff->setDestinationChannelID(iDestination);
    IABGain leftCoeff, rightCoeff;
    leftCoeff.setIABGain(kLeftCoeff);
    rightCoeff.setIABGain(kRightCoeff);
    coeff->setRemapCoeffVector(std::vector<IABGain>{leftCoeff, rightCoeff});
    block->SetRemapCoeffArray(std::vector<IABRemapCoeff *>{coeff});
    blocks.push_back(block);
  }
  remap->SetRemapSubBlocks(blocks);
  std::vector<IABElement *> const bedSub = {remap};
  CHECK((kIABNoError) == (bed->SetSubElements(bedSub)));

  IABFrameInterface *frame = IABFrameInterface::Create(NULL);
  frame->SetSampleRate(kIABSampleRate_48000Hz);
  frame->SetFrameRate(kIABFrameRate_24FPS);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(2));
  std::vector<IABElement *> elements = {leftData, bed};
  if (!iSilentRight) {
    elements.insert(elements.begin() + 1, rightData);
  } else {
    delete rightData;
  }
  CHECK((kIABNoError) == (frame->SetSubElements(elements)));
  return frame;
}

std::unique_ptr<RenderUtils::IRendererConfiguration>
LoadConfig(std::string const &iConfig = c916cfg) {
  return std::unique_ptr<RenderUtils::IRendererConfiguration>(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          const_cast<char *>(iConfig.c_str())));
}

// The energy of each output channel.
using ChannelEnergy = std::vector<double>;

ChannelEnergy Energy(std::vector<std::vector<float>> const &iBuffers) {
  ChannelEnergy energy;
  for (std::vector<float> const &buffer : iBuffers) {
    double sum = 0;
    for (float const v : buffer) {
      sum += static_cast<double>(v) * static_cast<double>(v);
    }
    energy.push_back(sum);
  }
  return energy;
}

std::size_t ActiveChannels(ChannelEnergy const &iEnergy) {
  std::size_t count = 0;
  for (double const e : iEnergy) {
    if (e > 1e-9) {
      count++;
    }
  }
  return count;
}

using Buffers = std::vector<std::vector<float>>;

Buffers MakeBuffers(uint32_t iChannels) {
  return Buffers(iChannels, std::vector<float>(kFrameSamples, 0.0f));
}

std::vector<float *> PointersTo(Buffers &ioBuffers) {
  std::vector<float *> pointers;
  for (std::vector<float> &buffer : ioBuffers) {
    pointers.push_back(buffer.data());
  }
  return pointers;
}

// The remapped centre channel: the left and right sources, each scaled by its
// bed channel gain and its remap coefficient. A silent right source adds
// nothing.
double ExpectedRemap(uint32_t iSample, bool iSilentRight) {
  double const left = double(LeftSample(iSample)) * kLeftGain * kLeftCoeff;
  double const right =
      iSilentRight ? 0.0
                   : double(RightSample(iSample)) * kRightGain * kRightCoeff;
  return left + right;
}

Buffers RenderBuffersSingleThread(IABFrameInterface *iFrame,
                                  std::string const &iConfig = c916cfg) {
  auto config = LoadConfig(iConfig);
  std::unique_ptr<IABRendererInterface, void (*)(IABRendererInterface *)>
      renderer(IABRendererInterface::Create(*config),
               &IABRendererInterface::Delete);
  uint32_t const outputs = renderer->GetOutputChannelCount();
  Buffers buffers = MakeBuffers(outputs);
  std::vector<float *> pointers = PointersTo(buffers);
  std::unique_ptr<IABFrameInterface, void (*)(IABFrameInterface *)> const frame(
      iFrame, &IABFrameInterface::Delete);
  IABRenderedOutputSampleCountType rendered = 0;
  CHECK((kIABNoError) ==
        (renderer->RenderIABFrame(
            *frame, pointers.data(),
            static_cast<IABRenderedOutputChannelCountType>(outputs),
            kFrameSamples, rendered)));
  return buffers;
}

#ifdef MT_RENDERER_ENABLED
Buffers RenderBuffersMultiThread(IABFrameInterface *iFrame,
                                 std::string const &iConfig = c916cfg,
                                 uint32_t iThreads = 1) {
  auto config = LoadConfig(iConfig);
  std::unique_ptr<IABRendererMTInterface, void (*)(IABRendererMTInterface *)>
      renderer(IABRendererMTInterface::Create(*config, iThreads),
               &IABRendererMTInterface::Delete);
  uint32_t const outputs = renderer->GetOutputChannelCount();
  Buffers buffers = MakeBuffers(outputs);
  std::vector<float *> pointers = PointersTo(buffers);
  std::unique_ptr<IABFrameInterface, void (*)(IABFrameInterface *)> const frame(
      iFrame, &IABFrameInterface::Delete);
  CHECK((kIABNoError) ==
        (renderer->RenderIABFrame(
            *frame, pointers.data(),
            static_cast<IABRenderedOutputChannelCountType>(outputs),
            kFrameSamples)));
  return buffers;
}

ChannelEnergy RenderMultiThread(Scene const &iScene) {
  return Energy(RenderBuffersMultiThread(BuildFrame(iScene)));
}
#endif // MT_RENDERER_ENABLED

ChannelEnergy RenderSingleThread(Scene const &iScene) {
  return Energy(RenderBuffersSingleThread(BuildFrame(iScene)));
}

} // namespace

TEST_CASE(
    "IABRendererSceneTests: ASnapToleranceOfOneMovesTheObjectOntoOneSpeaker") {
  Scene scene;
  scene.snap = true;
  scene.snapTolerance = 4095;
  do {
    INFO(SelfcheckFormat("single-thread renderer"));
    CHECK((ActiveChannels(RenderSingleThread(scene))) == (1u));
  } while (false);
#ifdef MT_RENDERER_ENABLED
  do {
    INFO(SelfcheckFormat("multi-thread renderer"));
    CHECK((ActiveChannels(RenderMultiThread(scene))) == (1u));
  } while (false);
#endif
}

TEST_CASE(
    "IABRendererSceneTests: ASmallSnapToleranceLeavesAFarObjectUnsnapped") {
  Scene scene;
  scene.snap = true;
  scene.snapTolerance = 100; // 100 / 4095 of the unit cube, about 0.024
  do {
    INFO(SelfcheckFormat("single-thread renderer"));
    CHECK((ActiveChannels(RenderSingleThread(scene))) > (1u));
  } while (false);
#ifdef MT_RENDERER_ENABLED
  do {
    INFO(SelfcheckFormat("multi-thread renderer"));
    CHECK((ActiveChannels(RenderMultiThread(scene))) > (1u));
  } while (false);
#endif
}

#ifdef MT_RENDERER_ENABLED
TEST_CASE("IABRendererSceneTests: "
          "ADecorrelatedObjectHasTheSameEnergyPerChannelOnBothRenderers") {
  Scene scene;
  scene.decorrelate = true;
  ChannelEnergy const single = RenderSingleThread(scene);
  ChannelEnergy const multi = RenderMultiThread(scene);
  REQUIRE((single.size()) == (multi.size()));
  CHECK((ActiveChannels(single)) > (1u));
  for (std::size_t c = 0; c < single.size(); c++) {
    INFO(SelfcheckFormat("channel %zu", c));
    CHECK((std::fabs(single[c] - multi[c])) <= (1e-3 * (single[c] + 1.0)));
  }
}
#endif

namespace {

// The renderers a scene is rendered with: 0 is the single-thread renderer, any
// other value is the multi-thread renderer with that many worker threads.
#ifdef MT_RENDERER_ENABLED
int const kRenderers[] = {0, 1, 3};
#else
int const kRenderers[] = {0};
#endif

Buffers RenderWith(int iRenderer, IABFrameInterface *iFrame,
                   std::string const &iConfig) {
#ifdef MT_RENDERER_ENABLED
  if (iRenderer != 0) {
    return RenderBuffersMultiThread(iFrame, iConfig,
                                    static_cast<uint32_t>(iRenderer));
  }
#else
  static_cast<void>(iRenderer); // the single-thread renderer only
#endif
  return RenderBuffersSingleThread(iFrame, iConfig);
}

} // namespace

TEST_CASE("IABRendererSceneTests: "
          "ARemappedChannelIsTheScaledSumOfTheSourceChannels") {
  for (int const renderer : kRenderers) {
    Buffers const out = RenderWith(renderer, BuildRemapFrame(), c916cfg);
    ChannelEnergy const energy = Energy(out);
    REQUIRE_FALSE(out.empty());
    double expectedEnergy = 0;
    for (uint32_t s = 0; s < kFrameSamples; ++s) {
      double const v = ExpectedRemap(s, false);
      expectedEnergy += v * v;
    }
    // The remapped signal is on one output channel and nowhere else.
    std::size_t matching = 0;
    for (std::size_t c = 0; c < out.size(); c++) {
      if (std::fabs(energy[c] - expectedEnergy) > 1e-3 * expectedEnergy) {
        continue;
      }
      matching++;
      for (uint32_t s = 0; s < kFrameSamples; ++s) {
        double const v = ExpectedRemap(s, false);
        INFO(SelfcheckFormat("renderer %d, sample %u", renderer, s));
        CHECK((std::fabs(out[c][s] - v)) <= (1e-4));
      }
    }
    INFO(SelfcheckFormat("renderer %d", renderer));
    CHECK((matching) == (1u));
  }
}

TEST_CASE("IABRendererSceneTests: "
          "ARemapToAChannelOutsideTheLayoutScalesWithTheSourceGains") {
  // The top surround channel is not in the 5.1 layout: the remapped signal is
  // rendered as an object. Halving every source gain halves the signal, so the
  // energy falls to a quarter.
  for (int const renderer : kRenderers) {
    auto render = [&](float iGainFactor) {
      IABFrameInterface *frame =
          BuildRemapFrame(kIABChannelID_LeftTopSurround, iGainFactor);
      Buffers const out = RenderWith(renderer, frame, c51cfg);
      double total = 0;
      for (double const e : Energy(out)) {
        total += e;
      }
      return total;
    };
    double const full = render(1.0f);
    double const half = render(0.5f);
    INFO(SelfcheckFormat("renderer %d", renderer));
    CHECK((full) > (0.0));
    CHECK((std::fabs(half - full / 4.0)) <= (1e-3 * full));
  }
}

TEST_CASE("IABRendererSceneTests: "
          "ASourceChannelWithNoAudioIsSilentInTheRemap") {
  // The renderer must clear the buffer of a source channel that has no audio
  // element. A block of the same size is filled and freed first, so that a
  // buffer that is not cleared very likely shows it (best effort: the allocator
  // may not reuse the block; the energy check below holds either way).
  for (int const renderer : kRenderers) {
    {
      std::vector<float> dirt(std::size_t{2} * kFrameSamples, 1.0f);
      // Read it through a volatile, so the allocation is not optimized away.
      volatile float const sink = dirt[kFrameSamples];
      static_cast<void>(sink);
    }
    Buffers const out = RenderWith(
        renderer, BuildRemapFrame(kIABChannelID_Center, 1.0f, true), c916cfg);
    double expectedEnergy = 0;
    for (uint32_t s = 0; s < kFrameSamples; ++s) {
      double const v = ExpectedRemap(s, true);
      expectedEnergy += v * v;
    }
    // A silent expectation would make the energy check below vacuous.
    CHECK((expectedEnergy) > (0.0));
    std::size_t matching = 0;
    for (double const e : Energy(out)) {
      if (std::fabs(e - expectedEnergy) <= 1e-3 * expectedEnergy) {
        matching++;
      }
    }
    INFO(SelfcheckFormat("renderer %d", renderer));
    CHECK((matching) == (1u));
  }
}
