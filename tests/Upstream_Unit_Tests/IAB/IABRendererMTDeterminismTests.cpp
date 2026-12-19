// IABRendererMT assigns each object and bed job to a fixed worker thread, so
// two renderers of the same thread count give bit-identical output for the
// same input, however the operating system schedules the threads.

// Kept for the features of the render-core branch of this fork (see
// docs/moved-to-render-core.md): nothing here builds without them.
#ifdef IAB_RENDER_CORE_FEATURES
#include <catch2/catch_message.hpp>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABErrors.h"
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

// Renders kFrames float frames of kBeds beds and kObjects moving objects
// (every 4th decorrelated, some with spread, snap and zone gains) with a
// renderer of iThreads worker threads; returns every output sample.
std::vector<float> Render(uint32_t iThreads) {
  std::unique_ptr<RenderUtils::IRendererConfiguration> config(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
  std::unique_ptr<IABRendererMTInterface,
                  decltype(&IABRendererMTInterface::Delete)>
      renderer(IABRendererMTInterface::Create(*config, iThreads, false),
               &IABRendererMTInterface::Delete);
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(kFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  std::vector<std::vector<float>> audio(kBeds * kBedChannels + kObjects,
                                        std::vector<float>(kFrameSamples));
  std::vector<float> result;
  for (uint32_t f = 0; f < kFrames; ++f) {
    IABFloatFrame frame;
    frame.sampleRate = kIABSampleRate_48000Hz;
    frame.frameRate = kIABFrameRate_24FPS;
    for (uint32_t a = 0; a < audio.size(); ++a) {
      for (uint32_t s = 0; s < kFrameSamples; ++s) {
        audio[a][s] = Tone(f, a, s);
      }
    }
    for (uint32_t b = 0; b < kBeds; ++b) {
      IABFloatBed bed;
      bed.metadataId = static_cast<IABMetadataIDType>(1 + b);
      for (uint32_t c = 0; c < kBedChannels; ++c) {
        IABFloatBedChannel channel;
        channel.channelId = kBed[c];
        channel.samples = audio[b * kBedChannels + c].data();
        bed.channels.push_back(channel);
      }
      frame.beds.push_back(bed);
    }
    for (uint32_t j = 0; j < kObjects; ++j) {
      IABFloatObject object;
      object.metadataId = static_cast<IABMetadataIDType>(1 + kBeds + j);
      object.samples = audio[kBeds * kBedChannels + j].data();
      for (uint32_t s = 0; s < kPansPerFrame; ++s) {
        IABFloatPan pan;
        float const index = static_cast<float>(j);
        float const t = 0.01f * static_cast<float>(f * kPansPerFrame + s);
        pan.x = std::fmod(0.07f * index + t, 1.0f);
        pan.y = std::fmod(0.11f * index + 0.5f * t, 1.0f);
        pan.z = static_cast<float>(j % 3) * 0.5f;
        pan.gain = 0.3f + 0.01f * index;
        pan.decorrelate = j % 4 == 0;
        pan.snap = j % 7 == 1;
        pan.snapTolerance = pan.snap ? 0.1f : 0.0f;
        pan.zoneControl = j % 9 == 2;
        for (int z = 0; z < 9; ++z) {
          pan.zoneGains[z] = z % 2 == 0 ? 1.0f : 0.25f;
        }
        if (j % 5 == 3) {
          pan.spreadX = pan.spreadY = pan.spreadZ = 0.3f;
        }
        object.pans.push_back(pan);
      }
      frame.objects.push_back(object);
    }
    REQUIRE((kIABNoError) ==
            (renderer->RenderFloatFrame(frame, pointers.data(), outputs,
                                        kFrameSamples)));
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

} // namespace
#endif // IAB_RENDER_CORE_FEATURES
