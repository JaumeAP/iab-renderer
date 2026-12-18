// IABRendererMT with several worker threads gives the output of one worker
// thread: the threads add their objects and beds into the outputs in another
// order, so the samples agree within float rounding, not bit for bit. Renders
// of the same pool size are bit identical, since each object and bed goes to a
// fixed thread. A characterisation test for the per-thread accumulation of the
// outputs and for the job assignment.

#include <algorithm>
#include <catch2/catch_message.hpp>
#include <cmath>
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

struct ObjectSpec {
  float x, y, z;
  float gain;
  float spread; // 1D spread, 0 for none
  bool snap;
  bool zones;
  bool decorrelate;
};

// When set, the decorrelated object has gain 0 (DecorrelatedObjectIsHeard).
bool gMuteDecorrelated = false;
// When set, the frames after the first have one object only
// (FewerObjectsLater).
bool gFewerLater = false;

// The audio of the frame as PCM elements, which the renderer unpacks in asset
// jobs of the shared queue, instead of float elements, which need none.
bool gPcm = false;
// Frames Render renders (VBAPCacheResetKeepsTheRender sets more).
uint32_t gFrames = 3;
// The object of Objects() that gEmptyPans leaves without pan sub-blocks.
constexpr uint32_t kEmptyPanObject = 5;
// When set, one object of the frame has no pan sub-blocks, which the renderer
// refuses (ErrorFrameIsRefused).
bool gEmptyPans = false;
// When set, Render renders a refused frame before its frames.
bool gRefusedFirst = false;

// Sets a flag for a scope: a failed REQUIRE leaves no flag set for the next
// test case.
template <typename T> class ScopedSet {
public:
  ScopedSet(T &ioFlag, T iValue) : flag_(ioFlag), saved_(ioFlag) {
    flag_ = iValue;
  }
  ~ScopedSet() { flag_ = saved_; }
  ScopedSet(ScopedSet const &) = delete;
  ScopedSet &operator=(ScopedSet const &) = delete;

private:
  T &flag_;
  T saved_;
};

// The objects of the test: distinct positions, one with spread, one with snap,
// one with zone gains, one decorrelated.
std::vector<ObjectSpec> Objects(uint32_t iFrame) {
  static_assert(kEmptyPanObject < 16, "the refused object must exist");
  std::vector<ObjectSpec> objects;
  for (uint32_t j = 0; j < 16; ++j) {
    float const t = 0.05f * static_cast<float>(iFrame);
    ObjectSpec const o = {std::fmod(0.07f * j + t, 1.0f),
                          std::fmod(0.13f * j + 0.5f * t, 1.0f),
                          (j % 3) * 0.5f,
                          0.5f + 0.03f * j,
                          0.0f,
                          false,
                          false,
                          false};
    objects.push_back(o);
  }
  objects[1].spread = 0.3f;
  objects[2].snap = true;
  objects[3].zones = true;
  objects[4].decorrelate = true;
  if (gMuteDecorrelated) {
    objects[4].gain = 0.0f;
  }
  if (gFewerLater && iFrame > 0) {
    objects.resize(1);
  }
  return objects;
}

// The samples of channel iChannel of frame iFrame: a distinct tone per channel.
// The parameter order is part of the existing interface.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
float Sample(uint32_t iFrame, uint32_t iChannel, uint32_t iSample,
             uint32_t iFrameSamples) {
  double const n = double(iFrame) * iFrameSamples + iSample;
  return static_cast<float>(0.1 * std::sin(n * (0.001 + 0.0007 * iChannel)));
}

void FillSubBlock(ObjectSpec const &iSpec, IABObjectSubBlock &oSub) {
  IABGain gain;
  gain.setIABGain(iSpec.gain);
  CartesianPosInUnitCube point;
  point.setIABObjectPosition(iSpec.x, iSpec.y, iSpec.z);
  IABObjectSnap snap = IABObjectSnap();
  snap.objectSnapPresent_ = iSpec.snap ? 1 : 0;
  snap.objectSnapTolerance_ = iSpec.snap ? 400 : 0;
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
  zones.objectZoneControl_ = iSpec.zones ? 1 : 0;
  for (int z = 0; z < 9 && iSpec.zones; ++z) {
    zones.zoneGains_[z].setIABZoneGain(z % 2 == 0 ? 1.0f : 0.25f);
  }
  IABObjectSpread spread;
  spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, iSpec.spread,
                            iSpec.spread, iSpec.spread);
  IABDecorCoeff decor = IABDecorCoeff();
  decor.decorCoefPrefix_ = iSpec.decorrelate ? kIABDecorCoeffPrefix_MaxDecor
                                             : kIABDecorCoeffPrefix_NoDecor;
  oSub.SetPanInfoExists(1);
  oSub.SetObjectGain(gain);
  oSub.SetObjectPositionFromUnitCube(point);
  oSub.SetObjectSnap(snap);
  oSub.SetObjectZoneGains9(zones);
  oSub.SetObjectSpread(spread);
  oSub.SetDecorCoef(decor);
}

// One frame: iBeds bed channels in one bed (the 10 of a 7.1.2 bed when iBeds),
// iObjects objects; float audio elements.
IABFrameInterface *MakeFrame(uint32_t iFrame, bool iBeds, bool iObjects,
                             IABSampleRateType iRate, uint32_t iFrameSamples) {
  static IABChannelIDType const kBed[10] = {kIABChannelID_Left,
                                            kIABChannelID_Center,
                                            kIABChannelID_Right,
                                            kIABChannelID_LeftSideSurround,
                                            kIABChannelID_LeftRearSurround,
                                            kIABChannelID_RightRearSurround,
                                            kIABChannelID_RightSideSurround,
                                            kIABChannelID_LFE,
                                            kIABChannelID_LeftTopSurround,
                                            kIABChannelID_RightTopSurround};
  std::vector<IABElement *> audio, elements;
  std::vector<float> samples(iFrameSamples);
  IABAudioDataIDType nextId = 1;
  auto data = [&](uint32_t iChannel) {
    for (uint32_t s = 0; s < iFrameSamples; ++s) {
      samples[s] = Sample(iFrame, iChannel, s, iFrameSamples);
    }
    if (gPcm) {
      // 24-bit samples as the 3 MSBs of an int32
      std::vector<int32_t> pcm(iFrameSamples);
      for (uint32_t s = 0; s < iFrameSamples; ++s) {
        pcm[s] = static_cast<int32_t>(samples[s] * 8388607.0f) * 256;
      }
      IABAudioDataPCM *element =
          new IABAudioDataPCM(kIABFrameRate_24FPS, iRate, kIABBitDepth_24Bit);
      element->SetAudioDataID(nextId);
      CHECK((kIABNoError) ==
            (element->PackMonoSamplesToPCM(pcm.data(), iFrameSamples)));
      audio.push_back(element);
      return nextId++;
    }
    IABAudioDataFloat *element = new IABAudioDataFloat(iFrameSamples);
    element->SetAudioDataID(nextId);
    element->SetSamples(samples.data(), iFrameSamples);
    audio.push_back(element);
    return nextId++;
  };
  uint32_t rendered = 0;
  if (iBeds) {
    IABBedDefinition *bed = new IABBedDefinition(kIABFrameRate_24FPS);
    bed->SetMetadataID(1);
    bed->SetConditionalBed(0);
    std::vector<IABChannel *> channels;
    for (uint32_t c = 0; c < 10; ++c) {
      IABChannel *channel = new IABChannel();
      IABGain unity;
      unity.setIABGain(1.0f);
      channel->SetChannelID(kBed[c]);
      channel->SetAudioDataID(data(c));
      channel->SetChannelGain(unity);
      channel->SetDecorInfoExists(0);
      channels.push_back(channel);
    }
    bed->SetBedChannels(channels);
    elements.push_back(bed);
    rendered += 10;
  }
  if (iObjects) {
    std::vector<ObjectSpec> const specs = Objects(iFrame);
    for (uint32_t j = 0; j < specs.size(); ++j) {
      IABObjectDefinition *object =
          new IABObjectDefinition(kIABFrameRate_24FPS);
      object->SetMetadataID(static_cast<IABMetadataIDType>(2 + j));
      object->SetAudioDataID(data(10 + j));
      object->SetConditionalObject(0);
      std::vector<IABObjectSubBlock *> subs;
      for (uint32_t s = 0; s < (gEmptyPans && j == kEmptyPanObject ? 0u : 8u);
           ++s) {
        IABObjectSubBlock *sub = new IABObjectSubBlock();
        FillSubBlock(specs[j], *sub);
        subs.push_back(sub);
      }
      object->SetPanSubBlocks(subs);
      elements.push_back(object);
    }
    rendered += static_cast<uint32_t>(specs.size());
  }
  IABFrameInterface *frame = IABFrameInterface::Create(NULL);
  frame->SetSampleRate(iRate);
  frame->SetFrameRate(kIABFrameRate_24FPS);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(rendered));
  audio.insert(audio.end(), elements.begin(), elements.end());
  CHECK((kIABNoError) == (frame->SetSubElements(audio)));
  return frame;
}

// Renders gFrames frames with a pool of iThreads and returns every output
// sample, frame after frame.
std::vector<float> Render(uint32_t iThreads, bool iBeds, bool iObjects,
                          IABSampleRateType iRate, uint32_t iFrameSamples) {
  std::unique_ptr<RenderUtils::IRendererConfiguration> config(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
  CHECK((config != nullptr));
  IABRendererMTInterface *renderer =
      IABRendererMTInterface::Create(*config, iThreads, false);
  CHECK((renderer != nullptr));
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(iFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  if (gRefusedFirst) {
    IABFrameInterface *refused;
    {
      ScopedSet<bool> const empty(gEmptyPans, true);
      refused = MakeFrame(0, iBeds, iObjects, iRate, iFrameSamples);
    }
    CHECK((kIABRendererObjectDefinitionError) ==
          (renderer->RenderIABFrame(*refused, pointers.data(), outputs,
                                    iFrameSamples)));
    IABFrameInterface::Delete(refused);
  }
  std::vector<float> all;
  for (uint32_t f = 0; f < gFrames; ++f) {
    IABFrameInterface *frame =
        MakeFrame(f, iBeds, iObjects, iRate, iFrameSamples);
    CHECK((kIABNoError) == (renderer->RenderIABFrame(*frame, pointers.data(),
                                                     outputs, iFrameSamples)));
    IABFrameInterface::Delete(frame);
    for (uint32_t c = 0; c < outputs; ++c) {
      all.insert(all.end(), buffers[c].begin(), buffers[c].end());
    }
  }
  IABRendererMTInterface::Delete(renderer);
  return all;
}

void ExpectSame(std::vector<float> const &iOne, std::vector<float> const &iMany,
                bool iExpectSignal) {
  REQUIRE((iOne.size()) == (iMany.size()));
  double energy = 0;
  std::size_t bad = 0;
  for (std::size_t i = 0; i < iOne.size(); ++i) {
    energy += double(iOne[i]) * iOne[i];
    if (std::fabs(iMany[i] - iOne[i]) >
        1e-6f * std::max(1.0f, std::fabs(iOne[i]))) {
      ++bad;
    }
  }
  CHECK((0u) == (bad));
  CHECK((iExpectSignal) == (energy > 0));
}

// iRepeats more renders of the same pool size give exactly the samples of the
// first.
// The parameter order is part of the existing interface.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void ExpectBitIdentical(uint32_t iThreads, int iRepeats) {
  std::vector<float> const first =
      Render(iThreads, true, true, kIABSampleRate_48000Hz, 2000);
  for (int run = 0; run < iRepeats; ++run) {
    std::vector<float> const again =
        Render(iThreads, true, true, kIABSampleRate_48000Hz, 2000);
    INFO("threads " << iThreads << " run " << run);
    REQUIRE((first.size()) == (again.size()));
    CHECK((std::memcmp(first.data(), again.data(),
                       first.size() * sizeof(float))) == (0));
  }
}

TEST_CASE("IABRendererMTAccumulation.SameAsOneThread") {
  ExpectSame(Render(1, true, true, kIABSampleRate_48000Hz, 2000),
             Render(4, true, true, kIABSampleRate_48000Hz, 2000), true);
}

TEST_CASE("IABRendererMTAccumulation.BedsOnly") {
  ExpectSame(Render(1, true, false, kIABSampleRate_48000Hz, 2000),
             Render(4, true, false, kIABSampleRate_48000Hz, 2000), true);
}

TEST_CASE("IABRendererMTAccumulation.EmptyFrame") {
  ExpectSame(Render(1, false, false, kIABSampleRate_48000Hz, 2000),
             Render(4, false, false, kIABSampleRate_48000Hz, 2000), false);
}

// The decorrelated object reaches the outputs: muting it changes them. (Both
// sides of SameAsOneThread would lose it alike if the decorrelation outputs
// were not added.)
TEST_CASE("IABRendererMTAccumulation.DecorrelatedObjectIsHeard") {
  std::vector<float> const heard =
      Render(4, false, true, kIABSampleRate_48000Hz, 2000);
  std::vector<float> muted;
  {
    ScopedSet<bool> const mute(gMuteDecorrelated, true);
    muted = Render(4, false, true, kIABSampleRate_48000Hz, 2000);
  }
  REQUIRE((heard.size()) == (muted.size()));
  double difference = 0;
  for (std::size_t i = 0; i < heard.size(); ++i) {
    difference += double(heard[i] - muted[i]) * (heard[i] - muted[i]);
  }
  CHECK((difference) > (1e-3));
}

// Frame 0 keeps every thread busy, the later frames give work to one: the idle
// threads still hold frame 0's outputs, which must not be added again.
TEST_CASE("IABRendererMTAccumulation.FewerObjectsLater") {
  ScopedSet<bool> const fewer(gFewerLater, true);
  std::vector<float> const one =
      Render(1, false, true, kIABSampleRate_48000Hz, 2000);
  std::vector<float> const many =
      Render(4, false, true, kIABSampleRate_48000Hz, 2000);
  ExpectSame(one, many, true);
}

// 16 frames of moving objects: one thread adds about 38 extended sources to its
// VBAP cache per frame, so the cache passes MAX_VBAP_CACHE_SIZE (250) and the
// thread clears it twice during the render; four threads stay below it. The
// render through the resets is the render without them.
TEST_CASE("IABRendererMTAccumulation.VBAPCacheResetKeepsTheRender") {
  ScopedSet<uint32_t> const frames(gFrames, 16);
  std::vector<float> const one =
      Render(1, true, true, kIABSampleRate_48000Hz, 2000);
  std::vector<float> const many =
      Render(4, true, true, kIABSampleRate_48000Hz, 2000);
  ExpectSame(one, many, true);
}

// Each object and bed goes to a fixed thread, so renders of the same pool size
// are bit identical, whichever thread the system runs first.
TEST_CASE("IABRendererMTAccumulation.RepeatedRendersAreBitIdentical") {
  for (uint32_t const threads : {2u, 4u, 8u}) {
    ExpectBitIdentical(threads, 5);
  }
}

// The assets of the frame are decoded by jobs of the shared queue, then the
// objects and beds go to the threads' own queues: one thread and four give the
// same render, and repeated renders are bit identical.
TEST_CASE("IABRendererMTAccumulation.PcmAssetsSameAsOneThread") {
  ScopedSet<bool> const pcm(gPcm, true);
  std::vector<float> const one =
      Render(1, true, true, kIABSampleRate_48000Hz, 2000);
  std::vector<float> const many =
      Render(4, true, true, kIABSampleRate_48000Hz, 2000);
  ExpectSame(one, many, true);
}

TEST_CASE("IABRendererMTAccumulation.PcmAssetsRepeatedRendersAreBitIdentical") {
  ScopedSet<bool> const pcm(gPcm, true);
  ExpectBitIdentical(4, 5);
}

// A frame with an object that has no pan sub-blocks is refused after some jobs
// were queued: the jobs are dropped, so the frames after it render as on a
// renderer that never saw it, bit for bit. (Jobs left behind would run on the
// refused frame's freed elements.)
TEST_CASE("IABRendererMTAccumulation.ErrorFrameIsRefused") {
  for (uint32_t const threads : {2u, 4u}) {
    std::vector<float> const clean =
        Render(threads, true, true, kIABSampleRate_48000Hz, 2000);
    ScopedSet<bool> const refused(gRefusedFirst, true);
    std::vector<float> const after =
        Render(threads, true, true, kIABSampleRate_48000Hz, 2000);
    INFO("threads " << threads);
    REQUIRE((clean.size()) == (after.size()));
    CHECK((std::memcmp(clean.data(), after.data(),
                       clean.size() * sizeof(float))) == (0));
  }
}

TEST_CASE("IABRendererMTAccumulation.At96k") {
  ExpectSame(Render(1, true, true, kIABSampleRate_96000Hz, 4000),
             Render(4, true, true, kIABSampleRate_96000Hz, 4000), true);
}

} // namespace
