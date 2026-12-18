// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the speaker gain values of IABVBAP::VBAPRenderer, for point
// and extended sources, on a horizontal layout (5.1: speaker pairs) and on a
// layout with height (9.1.6: speaker triangles).
//
// A source on a speaker goes to that speaker only. The other gains are
// characterization values taken from this implementation: the standard gives
// no numbers for the sphere sampling of an extended source. They are not
// normalized.

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/VBAPRenderer/VBAPRendererDataStructures.h"
#include "renderer/VBAPRenderer/VBAPRendererErrors.h"
#include "renderutils/IRendererConfiguration.h"
#include "renderutils/RenderPatch.h"
#include "renderutils/RenderSpeaker.h"
#include "selfcheck_format.h"
#include "testcfg.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace IABVBAP;

namespace {

struct Source {
  float x, y, z;
  float aperture;
  float divergence;
};

class VBAPGainFixture {
public:
  explicit VBAPGainFixture(std::string const &iConfig)
      : config_(RenderUtils::IRendererConfigurationFile::FromBuffer(
            const_cast<char *>(iConfig.c_str()))) {
    REQUIRE((config_ != nullptr));
    config_->GetSpeakers(speakers_);
    config_->GetPatches(patches_);
    config_->GetChannelCount(channelCount_);
    renderer_.InitWithConfig(config_.get());
  }

  std::vector<float> Render(Source const &iSource) {
    vbapRendererExtendedSource source(static_cast<uint32_t>(speakers_->size()),
                                      channelCount_);
    CHECK((kVBAPNoError) == (source.SetPosition(CoreUtils::Vector3(
                                iSource.x, iSource.y, iSource.z))));
    CHECK((kVBAPNoError) == (source.SetAperture(iSource.aperture)));
    CHECK((kVBAPNoError) == (source.SetDivergence(iSource.divergence)));
    CHECK((kVBAPNoError) == (renderer_.RenderExtendedSource(&source)));
    return source.renderedSpeakerGains_;
  }

  RenderUtils::RenderSpeaker const &Speaker(int32_t iIndex) const {
    return (*speakers_)[static_cast<std::size_t>(iIndex)];
  }

  std::vector<RenderUtils::RenderPatch> const &Patches() const {
    return *patches_;
  }

  std::size_t SpeakerCount() const { return speakers_->size(); }

private:
  std::unique_ptr<RenderUtils::IRendererConfiguration> config_;
  std::vector<RenderUtils::RenderSpeaker> const *speakers_ = nullptr;
  std::vector<RenderUtils::RenderPatch> const *patches_ = nullptr;
  uint32_t channelCount_ = 0;
  VBAPRenderer renderer_;
};

Source TowardsSpeaker(RenderUtils::RenderSpeaker const &iSpeaker) {
  CoreUtils::Vector3 const &p = iSpeaker.getPosition();
  return Source{p.getX(), p.getY(), p.getZ(), 0.0f, 0.0f};
}

// The table is built once at start up from constant data.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization,cert-err58-cpp)
const std::vector<Source> kSources = {
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f},  {1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {-0.5f, 0.8f, 0.0f, 0.0f, 0.0f}, {0.3f, 0.4f, 0.8f, 0.0f, 0.0f},
    {0.0f, 0.0f, 1.0f, 0.0f, 0.0f},  {0.0f, 1.0f, 0.3f, 0.5f, 0.6f},
    {1.0f, 0.5f, 0.2f, 0.3f, 0.0f},  {-1.0f, -1.0f, 0.5f, 0.0f, 0.8f},
    {0.5f, -0.5f, 0.6f, 0.9f, 0.4f}};

const float kGolden51[9][7] = {
    {0.000000f, 1.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f},
    {0.000000f, 0.000000f, 0.347296f, 0.000000f, 0.879385f, 0.000000f,
     0.000000f},
    {0.993217f, 0.000000f, 0.000000f, 0.035533f, 0.000000f, 0.000000f,
     0.000000f},
    {0.000000f, 0.000000f, 0.515015f, 0.000000f, 0.064374f, 0.000000f,
     0.847998f},
    {0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     1.000000f},
    {216.205261f, 150.628281f, 216.205322f, 44.782192f, 44.782211f, 0.000000f,
     226.609909f},
    {0.000000f, 0.000000f, 82.224472f, 0.000000f, 62.361362f, 0.000000f,
     25.218096f},
    {1.269996f, 0.000000f, 0.000000f, 38.056801f, 19.099712f, 0.000000f,
     10.443585f},
    {0.077179f, 0.421930f, 163.120941f, 678.030518f, 1075.216919f, 0.000000f,
     695.232666f},
};

const float kGolden916[9][18] = {
    {0.000000f, 1.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f},
    {0.000000f, 0.000000f, 0.000000f, 0.000000f, 1.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f},
    {0.868791f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.135204f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f},
    {0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.126439f, 0.085791f, 0.000000f, 0.450776f, 0.501722f, 0.000000f},
    {0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 0.577350f, 0.000000f, 0.000000f, 0.577350f, 0.000000f},
    {40.911983f, 91.941154f, 40.911980f, 8.179159f, 8.179172f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 94.805534f, 94.805565f,
     134.499573f, 39.568218f, 0.000000f, 134.499573f, 39.568237f, 0.000000f},
    {0.000000f, 0.000000f, 0.000000f, 0.000000f, 36.189903f, 0.000000f,
     0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 69.244408f,
     0.000000f, 0.000000f, 0.000000f, 1.247616f, 28.272776f, 0.000000f},
    {0.000000f, 0.000000f, 0.000000f, 10.691493f, 0.000000f, 7.222702f,
     1.366574f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 0.000000f,
     0.000000f, 1.888405f, 13.220316f, 0.000000f, 0.000000f, 1.768655f},
    {0.000000f, 0.000000f, 0.000000f, 6.069440f, 218.519821f, 75.636513f,
     142.330765f, 0.000000f, 0.000000f, 0.000000f, 0.000000f, 66.211487f,
     7.379637f, 107.478943f, 186.817017f, 34.155293f, 347.084991f, 284.830750f},
};

template <std::size_t N>
void CheckGolden(VBAPGainFixture &iFixture, float const (&iGolden)[9][N]) {
  REQUIRE((iFixture.SpeakerCount()) == (N));
  for (std::size_t s = 0; s < kSources.size(); s++) {
    std::vector<float> const gains = iFixture.Render(kSources[s]);
    REQUIRE((gains.size()) == (N));
    for (std::size_t c = 0; c < N; c++) {
      INFO(SelfcheckFormat("source %zu, speaker %zu", s, c));
      CHECK_THAT(gains[c],
                 Catch::Matchers::WithinRel(iGolden[s][c], 1e-3f) ||
                     Catch::Matchers::WithinAbs(iGolden[s][c], 1e-4f));
    }
  }
}

} // namespace

TEST_CASE(
    "IABVBAPGainValueTests: HorizontalLayoutGainsMatchTheRecordedValues") {
  VBAPGainFixture fixture(c51cfg);
  CheckGolden(fixture, kGolden51);
}

TEST_CASE("IABVBAPGainValueTests: HeightLayoutGainsMatchTheRecordedValues") {
  VBAPGainFixture fixture(c916cfg);
  CheckGolden(fixture, kGolden916);
}

TEST_CASE(
    "IABVBAPGainValueTests: APointSourceOnASpeakerGoesToThatSpeakerOnly") {
  for (std::string const *config : {&c51cfg, &c916cfg}) {
    VBAPGainFixture fixture(*config);
    for (RenderUtils::RenderPatch const &patch : fixture.Patches()) {
      for (int32_t const index : {patch.s1_, patch.s2_}) {
        std::vector<float> const gains =
            fixture.Render(TowardsSpeaker(fixture.Speaker(index)));
        for (std::size_t c = 0; c < gains.size(); c++) {
          INFO(SelfcheckFormat("speaker %d, gain %zu", index, c));
          CHECK_THAT(
              gains[c],
              Catch::Matchers::WithinAbs(
                  c == static_cast<std::size_t>(index) ? 1.0 : 0.0, 1e-3));
        }
      }
    }
  }
}
