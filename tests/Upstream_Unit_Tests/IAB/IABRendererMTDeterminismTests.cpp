// IABRendererMT assigns each object and bed job to a fixed worker thread, so
// two renderers of the same thread count give bit-identical output for the
// same input, however the operating system schedules the threads.

#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "common/IABElements.h"
#include "IABRendererAPI.h"
#include "renderutils/IRendererConfiguration.h"
#include "testcfg.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

uint32_t const kObjects = 40;
uint32_t const kFrameSamples = 2000;
uint32_t const kFrames = 4;

// Renders kFrames float frames of kObjects moving objects with a renderer of
// iThreads worker threads; returns every output sample.
std::vector<float> Render(uint32_t iThreads) {
  std::unique_ptr<RenderUtils::IRendererConfiguration> config(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
  IABRendererMTInterface *renderer =
      IABRendererMTInterface::Create(*config, iThreads, false);
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs,
                                          std::vector<float>(kFrameSamples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  std::vector<std::vector<float>> audio(kObjects,
                                        std::vector<float>(kFrameSamples));
  std::vector<float> result;
  for (uint32_t f = 0; f < kFrames; ++f) {
    IABFloatFrame frame;
    frame.sampleRate = kIABSampleRate_48000Hz;
    frame.frameRate = kIABFrameRate_24FPS;
    for (uint32_t j = 0; j < kObjects; ++j) {
      for (uint32_t s = 0; s < kFrameSamples; ++s) {
        double const n = double(f) * kFrameSamples + s;
        audio[j][s] =
            static_cast<float>(0.05 * std::sin(n * (0.001 + 0.0007 * j)));
      }
      IABFloatObject object;
      object.metadataId = static_cast<IABMetadataIDType>(1 + j);
      object.samples = audio[j].data();
      for (uint32_t s = 0; s < 8; ++s) {
        IABFloatPan pan;
        float const index = static_cast<float>(j);
        float const t = 0.01f * static_cast<float>(f * 8 + s);
        pan.x = std::fmod(0.07f * index + t, 1.0f);
        pan.y = std::fmod(0.11f * index + 0.5f * t, 1.0f);
        pan.z = (j % 3) * 0.5f;
        pan.gain = 0.3f + 0.01f * index;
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
  IABRendererMTInterface::Delete(renderer);
  return result;
}

bool BitIdentical(std::vector<float> const &iA, std::vector<float> const &iB) {
  return iA.size() == iB.size() &&
         std::memcmp(iA.data(), iB.data(), iA.size() * sizeof(float)) == 0;
}

TEST_CASE("IABRendererMTDeterminism.SameThreadCountIsBitIdentical") {
  for (uint32_t threads : {2u, 4u, 8u}) {
    auto const first = Render(threads);
    double energy = 0;
    for (float v : first) {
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
