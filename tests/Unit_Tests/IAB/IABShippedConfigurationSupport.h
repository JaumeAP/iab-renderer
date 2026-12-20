// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// What the tests of the shipped loudspeaker configurations
// (IABShippedConfigurationTests.cpp, IABShippedConfigurationStressTests.cpp)
// share: the table of the files of configurations/, reading a file, the
// renderer wrapper over the single-thread and multi-thread renderers, and the
// builders of the object, PCM and frame elements. This header is the only
// place that tests MT_RENDERER_ENABLED, in one block: without the multi-thread
// renderer a stand-in type takes its place so that the rest compiles, and the
// tests that need the multi-thread renderer test kHasMultiThread and skip.
// Header only: every function is inline. The directory of the files is
// IAB_TEST_CONFIGURATIONS_DIR.
#ifndef IAB_SHIPPED_CONFIGURATION_SUPPORT_H
#define IAB_SHIPPED_CONFIGURATION_SUPPORT_H

#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "IABRendererAPI.h"
#include "common/IABElements.h"
#include "renderutils/IRendererConfiguration.h"
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace IABShippedTest {

using namespace SMPTE::ImmersiveAudioBitstream;

struct ShippedConfig {
  char const *baseName;
  std::size_t channels;
};

// The file name is baseName + ".vbap.cfg"; channels is the literal expected
// output channel count.
inline ShippedConfig const kShipped[] = {
    {"IAB_c2.0", 2},           {"IAB_c5.1.4", 10},
    {"IAB_c7.1.4", 12},        {"IABSDK-9-1-6_2021-09-15", 18},
    {"IABTesting-9-1-6", 18},  {"IABTesting-11-1-4", 20},
    {"IAB_c5.1.array", 26},    {"IAB_c7.1.array", 28},
    {"IAB_c7.1SDS.array", 28}, {"IAB_c9.1OH.array", 30},
    {"IAB_c11.1HT.array", 40}, {"IAB_c13.1HT.array", 42},
};

// The sub-blocks of an object in a frame at 24 fps.
inline uint32_t const kSubBlocks = 8;

inline std::string ConfigPath(std::string const &iBaseName) {
  return std::string(IAB_TEST_CONFIGURATIONS_DIR) + "/" + iBaseName +
         ".vbap.cfg";
}

// The text of a file; the test fails here when the file is missing or empty.
inline std::string ReadFile(std::string const &iPath) {
  std::ifstream const stream(iPath, std::ios::binary);
  INFO("configuration file " << iPath);
  REQUIRE(stream.is_open());
  std::ostringstream text;
  text << stream.rdbuf();
  REQUIRE_FALSE(text.str().empty());
  return text.str();
}

// The text of the shipped configuration file baseName + ".vbap.cfg".
inline std::string LoadConfigText(std::string const &iBaseName) {
  return ReadFile(ConfigPath(iBaseName));
}

// The multi-thread renderer, or a stand-in that is never created when it is
// not built (kHasMultiThread is false and CreateMulti answers nullptr).
#ifdef MT_RENDERER_ENABLED
inline constexpr bool kHasMultiThread = true;
using MultiRenderer = IABRendererMTInterface;
inline MultiRenderer *CreateMulti(RenderUtils::IRendererConfiguration &iConfig,
                                  uint32_t iPool, bool iNative96) {
  return iNative96 ? IABRendererMTInterface::Create(iConfig, iPool, false)
                   : IABRendererMTInterface::Create(iConfig, iPool);
}
#else
inline constexpr bool kHasMultiThread = false;
struct MultiRenderer {
  static void Delete(MultiRenderer *) {}
  uint32_t GetOutputChannelCount() const { return 0; }
  iabError RenderIABFrame(IABFrameInterface const &, float **, uint32_t,
                          uint32_t) const {
    return kIABNoError;
  }
};
inline MultiRenderer *CreateMulti(RenderUtils::IRendererConfiguration &,
                                  uint32_t, bool) {
  return nullptr;
}
#endif

enum class Kind : std::uint8_t {
  SingleThread,
  MultiThread,
  MultiThreadNative96,
};

// One renderer of a configuration text, single-thread or multi-thread. The
// multi-thread kinds exist only when kHasMultiThread.
class TestRenderer {
public:
  // iPool is the thread pool size of the multi-thread renderer (not used by
  // the single-thread one).
  static TestRenderer Create(Kind iKind, uint32_t iPool,
                             std::string const &iConfigText) {
    TestRenderer renderer;
    // The copy is needed: FromBuffer takes a writable buffer and may parse in
    // place, and the caller's text must stay intact for the next render. The
    // renderer keeps the copy and the configuration as long as it lives.
    renderer.text_ = iConfigText;
    renderer.config_.reset(RenderUtils::IRendererConfigurationFile::FromBuffer(
        renderer.text_.data()));
    REQUIRE(renderer.config_ != nullptr);
    if (iKind == Kind::SingleThread) {
      renderer.single_.reset(IABRendererInterface::Create(*renderer.config_));
      REQUIRE(renderer.single_ != nullptr);
      return renderer;
    }
    if (!kHasMultiThread) {
      FAIL("the multi-thread renderer is not built");
    }
    renderer.multi_.reset(CreateMulti(*renderer.config_, iPool,
                                      iKind == Kind::MultiThreadNative96));
    REQUIRE(renderer.multi_ != nullptr);
    return renderer;
  }

  uint32_t OutputChannelCount() const {
    if (multi_) {
      return multi_->GetOutputChannelCount();
    }
    return single_ ? single_->GetOutputChannelCount() : 0;
  }

  // Renders iFrame into ioOutputs (one pointer per output channel, each to
  // iSamples samples). oRendered is the samples rendered per channel: what the
  // single-thread renderer answers, iSamples for the multi-thread one.
  iabError Render(IABFrameInterface const &iFrame,
                  std::vector<float *> &ioOutputs, uint32_t iSamples,
                  IABRenderedOutputSampleCountType &oRendered) {
    auto const channels =
        static_cast<IABRenderedOutputChannelCountType>(ioOutputs.size());
    oRendered = iSamples;
    if (multi_) {
      return multi_->RenderIABFrame(iFrame, ioOutputs.data(), channels,
                                    iSamples);
    }
    return single_->RenderIABFrame(iFrame, ioOutputs.data(), channels, iSamples,
                                   oRendered);
  }

private:
  TestRenderer() = default;

  // Declared before the renderers: destroyed after them.
  std::string text_;
  std::unique_ptr<RenderUtils::IRendererConfiguration> config_;

  std::unique_ptr<IABRendererInterface, void (*)(IABRendererInterface *)>
      single_{nullptr, &IABRendererInterface::Delete};
  std::unique_ptr<MultiRenderer, void (*)(MultiRenderer *)> multi_{
      nullptr, &MultiRenderer::Delete};
};

struct Position {
  float x, y, z;
};

// A PCM element of 24-bit mono samples (the values are the left-aligned
// 32-bit form).
inline IABAudioDataPCM *MakePCM(IABAudioDataIDType iAudioDataID,
                                IABSampleRateType iSampleRate,
                                std::vector<int32_t> const &iSamples) {
  IABAudioDataPCM *element =
      new IABAudioDataPCM(kIABFrameRate_24FPS, iSampleRate, kIABBitDepth_24Bit);
  element->SetAudioDataID(iAudioDataID);
  CHECK((kIABNoError) ==
        (element->PackMonoSamplesToPCM(
            iSamples.data(), static_cast<uint32_t>(iSamples.size()))));
  return element;
}

// An object of kSubBlocks sub-blocks at 24 fps with the given gain; iPositions
// has one position per sub-block.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
inline IABObjectDefinition *MakeObject(IABMetadataIDType iMetadataID,
                                       IABAudioDataIDType iAudioDataID,
                                       std::vector<Position> const &iPositions,
                                       float iGain) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  REQUIRE((iPositions.size()) == (kSubBlocks));
  IABObjectDefinition *object = new IABObjectDefinition(kIABFrameRate_24FPS);
  object->SetMetadataID(iMetadataID);
  object->SetAudioDataID(iAudioDataID);
  object->SetConditionalObject(0);
  std::vector<IABObjectSubBlock *> subs;
  subs.reserve(kSubBlocks);
  for (Position const &position : iPositions) {
    IABObjectSubBlock *sub = new IABObjectSubBlock();
    IABGain gain;
    gain.setIABGain(iGain);
    CartesianPosInUnitCube point;
    point.setIABObjectPosition(position.x, position.y, position.z);
    IABObjectSnap const snap = IABObjectSnap();
    IABObjectZoneGain9 const zones = IABObjectZoneGain9();
    IABObjectSpread spread;
    spread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f, 0.0f,
                              0.0f);
    IABDecorCoeff const decor = IABDecorCoeff();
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
  return object;
}

// A frame at 24 fps of the elements (the frame takes their ownership).
inline IABFrameInterface *
MakeFrame(IABSampleRateType iSampleRate, uint32_t iMaxRendered,
          std::vector<IABElement *> const &iElements) {
  IABFrameInterface *frame = IABFrameInterface::Create(nullptr);
  frame->SetSampleRate(iSampleRate);
  frame->SetFrameRate(kIABFrameRate_24FPS);
  frame->SetMaxRendered(static_cast<IABMaxRenderedRangeType>(iMaxRendered));
  CHECK((kIABNoError) == (frame->SetSubElements(iElements)));
  return frame;
}

} // namespace IABShippedTest

#endif // IAB_SHIPPED_CONFIGURATION_SUPPORT_H
