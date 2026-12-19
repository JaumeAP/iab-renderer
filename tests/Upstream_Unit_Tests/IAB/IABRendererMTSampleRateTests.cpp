// IABRendererMT::RenderFloatFrame at 96 kHz: the gain smoothing takes the same
// time (10 ms) whether the frame is rendered to 48 kHz or at 96 kHz. The ramp
// of a gain change is capped at 1/480 of the range per sample at 48 kHz and at
// half of that at 96 kHz (twice the samples).
//
// Hand calculation, 24 fps, one object of constant input 1.0 whose gain goes
// from 0 (frame 1) to 1 (frame 2) at a speaker position, so one channel has
// the target gain T = 1. A sub-block is 500 samples at 96 kHz (250 at 48 kHz).
// The step to T is T / sub-block samples: 0.002 at 96 kHz, above the capped
// 96 kHz slope (1/480 / 2 = 0.00104) and below the 48 kHz one (1/480 =
// 0.00208); at 48 kHz it is 0.004, above the cap. So both renders are capped to
// a ramp of 960 (96 kHz) or 480 (48 kHz) samples, that goes on past the
// sub-block: the last sample of the first sub-block has reached about 0.52 T,
// where a 96 kHz render with the 48 kHz cap would have reached T.

// Kept for the features of the render-core branch of this fork (see
// docs/moved-to-render-core.md): nothing here builds without them.
#ifdef IAB_RENDER_CORE_FEATURES
#include <catch2/matchers/catch_matchers.hpp>
#include <cstdint>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "IABDataTypes.h"
#include "IABErrors.h"
#include "IABRendererAPI.h"
#include "renderutils/IRendererConfiguration.h"
#include "testcfg.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

// Renders a silent-gain frame then a unity-gain frame of one object at the
// front left speaker position (0, 0, 0), at 96 kHz, 24 fps. Returns the
// ratio, on the output channel of the largest final gain, of the last sample of
// the first sub-block of frame 2 to the last sample of the frame.
float FirstSubBlockEndRatio(bool iRender96kTo48k, float &oFinalGain) {
  std::unique_ptr<RenderUtils::IRendererConfiguration> config(
      RenderUtils::IRendererConfigurationFile::FromBuffer(
          (char *)c916cfg.c_str()));
  IABRendererMTInterface *renderer =
      IABRendererMTInterface::Create(*config, 1, iRender96kTo48k);
  uint32_t const samples = iRender96kTo48k ? 2000 : 4000;
  uint32_t const subBlock = samples / 8;
  auto const outputs = renderer->GetOutputChannelCount();
  std::vector<std::vector<float>> buffers(outputs, std::vector<float>(samples));
  std::vector<float *> pointers(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers[c] = buffers[c].data();
  }
  std::vector<float> input(samples, 1.0f);

  for (uint32_t f = 0; f < 2; ++f) {
    IABFloatPan pan;
    pan.x = pan.y = pan.z = 0.0f;
    pan.gain = f == 0 ? 0.0f : 1.0f;
    IABFloatObject object;
    object.metadataId = 1;
    object.samples = input.data();
    object.pans.assign(8, pan);
    IABFloatFrame frame;
    frame.sampleRate = kIABSampleRate_96000Hz;
    frame.frameRate = kIABFrameRate_24FPS;
    frame.objects.push_back(object);
    REQUIRE((kIABNoError) == (renderer->RenderFloatFrame(frame, pointers.data(),
                                                         outputs, samples)));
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

TEST_CASE("IABRendererMTSampleRate.RampTo48kOutput") {
  float finalGain = 0.0f;
  float const ratio = FirstSubBlockEndRatio(true, finalGain);
  // A speaker position has unit gain on its channel.
  CHECK_THAT(finalGain, Catch::Matchers::WithinAbs(1.0, 0.02));
  CHECK_THAT(ratio, Catch::Matchers::WithinAbs(0.52, 0.03));
}

TEST_CASE("IABRendererMTSampleRate.RampAt96kOutput") {
  float finalGain = 0.0f;
  float const ratio = FirstSubBlockEndRatio(false, finalGain);
  CHECK_THAT(finalGain, Catch::Matchers::WithinAbs(1.0, 0.02));
  // The ramp is twice as long in samples: the same fraction of the change is
  // done after the sub-block, not all of it.
  CHECK_THAT(ratio, Catch::Matchers::WithinAbs(0.52, 0.03));
}

} // namespace
#endif // IAB_RENDER_CORE_FEATURES
