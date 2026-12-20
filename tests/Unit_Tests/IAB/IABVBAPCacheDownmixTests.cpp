// Copyright © 2026 Jaume Puig. All rights reserved. See LICENSE.

// The hash-indexed extended source cache and the flat downmix table of
// VBAPRenderer give the gains of a direct computation: a cache hit equals a
// render by a renderer with an empty cache, and the channel gains equal the
// downmix written out by hand from the 5.1 configuration.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/VBAPRenderer/VBAPRendererDataStructures.h"
#include "renderer/VBAPRenderer/VBAPRendererErrors.h"
#include "renderutils/IRendererConfiguration.h"
#include "testcfg.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace IABVBAP;

namespace {

// A renderer on the 5.1 configuration of testcfg.h (7 speakers, the last one
// the virtual top speaker T; 6 channels).
class Fixture {
public:
  Fixture()
      : config_(RenderUtils::IRendererConfigurationFile::FromBuffer(
            const_cast<char *>(c51cfg.c_str()))),
        renderer_(new VBAPRenderer()) {
    REQUIRE(config_ != nullptr);
    REQUIRE(renderer_->InitWithConfig(config_) == kVBAPNoError);
  }
  Fixture(const Fixture &) = delete;
  Fixture &operator=(const Fixture &) = delete;
  ~Fixture() {
    delete renderer_;
    delete config_;
  }

  VBAPRenderer &Renderer() { return *renderer_; }

  static constexpr uint32_t kSpeakers = 7;
  static constexpr uint32_t kChannels = 6;

private:
  RenderUtils::IRendererConfiguration *config_;
  VBAPRenderer *renderer_;
};

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
vbapRendererExtendedSource MakeSource(float iAzimuth, float iElevation,
                                      float iAperture, float iDivergence,
                                      float iGain) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  vbapRendererExtendedSource source(Fixture::kSpeakers, Fixture::kChannels);
  // Unit vector: x right, y front, z up.
  REQUIRE(source.SetPosition(
              CoreUtils::Vector3(std::cos(iElevation) * std::sin(iAzimuth),
                                 std::cos(iElevation) * std::cos(iAzimuth),
                                 std::sin(iElevation))) == kVBAPNoError);
  REQUIRE(source.SetAperture(iAperture) == kVBAPNoError);
  REQUIRE(source.SetDivergence(iDivergence) == kVBAPNoError);
  REQUIRE(source.SetGain(iGain) == kVBAPNoError);
  return source;
}

// 5.1 configuration, written out by hand: channels L0 C1 R2 LS3 RS4 LFE5;
// speakers in the order of the file L C R LS RS LFE T; "m T L 0.25 R 0.25
// LS 0.25 RS 0.25" sends the top speaker to channels 0, 2, 3 and 4.
std::vector<float> HandDownmix(const std::vector<float> &iSpeakerGains,
                               float iTopCoefficient) {
  std::vector<float> channels(6, 0.0f);
  channels[0] = iSpeakerGains[0] + iTopCoefficient * iSpeakerGains[6];
  channels[1] = iSpeakerGains[1];
  channels[2] = iSpeakerGains[2] + iTopCoefficient * iSpeakerGains[6];
  channels[3] = iSpeakerGains[3] + iTopCoefficient * iSpeakerGains[6];
  channels[4] = iSpeakerGains[4] + iTopCoefficient * iSpeakerGains[6];
  channels[5] = iSpeakerGains[5];
  return channels;
}

bool Matches(const std::vector<float> &iActual,
             const std::vector<float> &iExpected) {
  if (iActual.size() != iExpected.size()) {
    return false;
  }
  for (std::size_t i = 0; i < iActual.size(); i++) {
    if (iActual[i] != Catch::Approx(iExpected[i]).epsilon(0).margin(1e-6)) {
      return false;
    }
  }
  return true;
}

std::vector<vbapRendererExtendedSource> Grid() {
  std::vector<vbapRendererExtendedSource> sources;
  for (int azimuth = -3; azimuth <= 3; azimuth++) {
    for (int elevation = 0; elevation <= 4; elevation++) {
      sources.push_back(MakeSource(
          0.5f * static_cast<float>(azimuth),
          0.3f * static_cast<float>(elevation),
          0.05f * static_cast<float>(elevation),
          0.02f * static_cast<float>(azimuth + 3),
          1.0f - 0.01f * static_cast<float>((azimuth + 3) * 5 + elevation)));
    }
  }
  return sources;
}

} // namespace

TEST_CASE("VBAPRenderer cache hits give the gains of an empty-cache render") {
  std::vector<vbapRendererExtendedSource> const grid = Grid();

  // Reference: each source rendered by a renderer whose cache is empty.
  std::vector<vbapRendererExtendedSource> reference = grid;
  for (std::size_t i = 0; i < reference.size(); i++) {
    Fixture fresh;
    REQUIRE(fresh.Renderer().RenderExtendedSource(&reference[i]) ==
            kVBAPNoError);
    REQUIRE(fresh.Renderer().GetVBAPCacheSize() == 1u);
  }

  Fixture cached;
  // First pass: every source is a miss and is added.
  std::vector<vbapRendererExtendedSource> first = grid;
  for (std::size_t i = 0; i < first.size(); i++) {
    REQUIRE(cached.Renderer().RenderExtendedSource(&first[i]) == kVBAPNoError);
    CHECK(first[i].renderedSpeakerGains_ == reference[i].renderedSpeakerGains_);
    CHECK(first[i].renderedChannelGains_ == reference[i].renderedChannelGains_);
  }
  REQUIRE(cached.Renderer().GetVBAPCacheSize() == grid.size());

  // Second pass, in another order: every source is a hit, nothing is added.
  std::vector<vbapRendererExtendedSource> second = grid;
  for (std::size_t n = 0; n < second.size(); n++) {
    std::size_t const i = (n * 7) % second.size(); // 7 is coprime with 35
    REQUIRE(cached.Renderer().RenderExtendedSource(&second[i]) == kVBAPNoError);
    CHECK(second[i].renderedSpeakerGains_ ==
          reference[i].renderedSpeakerGains_);
    CHECK(second[i].renderedChannelGains_ ==
          reference[i].renderedChannelGains_);
  }
  CHECK(cached.Renderer().GetVBAPCacheSize() == grid.size());

  // A cleanup after a pass that touched every entry keeps them all, and the
  // index still finds each one.
  cached.Renderer().CleanupPreviouslyRendered();
  CHECK(cached.Renderer().GetVBAPCacheSize() == grid.size());
  std::vector<vbapRendererExtendedSource> third = grid;
  for (std::size_t i = 0; i < third.size(); i += 2) {
    REQUIRE(cached.Renderer().RenderExtendedSource(&third[i]) == kVBAPNoError);
    CHECK(third[i].renderedChannelGains_ == reference[i].renderedChannelGains_);
  }
  CHECK(cached.Renderer().GetVBAPCacheSize() == grid.size());

  // The next cleanup drops the entries of the odd positions, untouched since
  // the last one; the even ones are still found, the odd ones rendered again.
  cached.Renderer().CleanupPreviouslyRendered();
  std::size_t const kept = (grid.size() + 1) / 2;
  CHECK(cached.Renderer().GetVBAPCacheSize() == kept);
  std::vector<vbapRendererExtendedSource> fourth = grid;
  for (std::size_t i = 0; i < fourth.size(); i++) {
    REQUIRE(cached.Renderer().RenderExtendedSource(&fourth[i]) == kVBAPNoError);
    CHECK(fourth[i].renderedSpeakerGains_ ==
          reference[i].renderedSpeakerGains_);
    CHECK(fourth[i].renderedChannelGains_ ==
          reference[i].renderedChannelGains_);
  }
  CHECK(cached.Renderer().GetVBAPCacheSize() == grid.size());
}

TEST_CASE("VBAPRenderer cache: a source off by one unit in any parameter is a "
          "miss") {
  Fixture cached;
  vbapRendererExtendedSource base = MakeSource(0.4f, 0.2f, 0.3f, 0.1f, 0.8f);
  REQUIRE(cached.Renderer().RenderExtendedSource(&base) == kVBAPNoError);
  REQUIRE(cached.Renderer().GetVBAPCacheSize() == 1u);

  // Negative control: the same source is a hit...
  vbapRendererExtendedSource same = base;
  REQUIRE(cached.Renderer().RenderExtendedSource(&same) == kVBAPNoError);
  CHECK(cached.Renderer().GetVBAPCacheSize() == 1u);

  // ...and each parameter moved by one float step is not.
  std::size_t expectedSize = 1;
  for (int parameter = 0; parameter < 6; parameter++) {
    vbapRendererExtendedSource other = base;
    switch (parameter) {
    case 0:
      other.position_.x = std::nextafter(other.position_.x, 2.0f);
      break;
    case 1:
      other.position_.y = std::nextafter(other.position_.y, 2.0f);
      break;
    case 2:
      other.position_.z = std::nextafter(other.position_.z, 2.0f);
      break;
    case 3:
      other.aperture_ = std::nextafter(other.aperture_, 2.0f);
      break;
    case 4:
      other.divergence_ = std::nextafter(other.divergence_, 2.0f);
      break;
    default:
      other.extSourceGain_ = std::nextafter(other.extSourceGain_, 2.0f);
      break;
    }
    REQUIRE(cached.Renderer().RenderExtendedSource(&other) == kVBAPNoError);
    expectedSize++;
    CHECK(cached.Renderer().GetVBAPCacheSize() == expectedSize);
  }
}

TEST_CASE("VBAPRenderer downmix equals the hand-written 5.1 downmix") {
  Fixture fixture;
  bool sawTopGain = false;
  for (vbapRendererExtendedSource source : Grid()) {
    REQUIRE(fixture.Renderer().RenderExtendedSource(&source) == kVBAPNoError);
    REQUIRE(source.renderedSpeakerGains_.size() == Fixture::kSpeakers);
    REQUIRE(source.renderedChannelGains_.size() == Fixture::kChannels);
    CHECK(Matches(source.renderedChannelGains_,
                  HandDownmix(source.renderedSpeakerGains_, 0.25f)));
    if (source.renderedSpeakerGains_[6] > 0.01f) {
      sawTopGain = true;
      // Negative control: a wrong coefficient for T is not accepted.
      CHECK_FALSE(Matches(source.renderedChannelGains_,
                          HandDownmix(source.renderedSpeakerGains_, 0.5f)));
    }
  }
  // The control above ran for at least one source with a gain on T.
  CHECK(sawTopGain);
}

TEST_CASE("VBAPRenderer downmix of the LFE channel goes to the LFE output") {
  Fixture fixture;
  vbapRendererLFEChannel lfe(Fixture::kSpeakers, Fixture::kChannels);
  REQUIRE(lfe.SetGain(0.5f) == kVBAPNoError);
  REQUIRE(fixture.Renderer().RenderLFEChannel(&lfe) == kVBAPNoError);
  // The LFE speaker has no "m" line: its gain goes to channel 5 alone.
  std::vector<float> const expected = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f};
  CHECK(Matches(lfe.channelGains_, expected));
}

namespace {

// A source of the grid with a gain on the top speaker T, rendered by iRenderer.
vbapRendererExtendedSource RenderWithTopGain(VBAPRenderer &iRenderer) {
  for (vbapRendererExtendedSource source : Grid()) {
    REQUIRE(iRenderer.RenderExtendedSource(&source) == kVBAPNoError);
    if (source.renderedSpeakerGains_[6] > 0.01f) {
      return source;
    }
  }
  FAIL("no source of the grid has a gain on the top speaker");
  return MakeSource(0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
}

} // namespace

TEST_CASE("VBAPRenderer downmix follows the configuration of the renderer") {
  // The same 5.1 configuration, the T line sending 0.5 instead of 0.25: the
  // same speaker count, another downmix.
  std::string second = c51cfg;
  std::string const oldLine = "m\tT\tL\t0.25\tR\t0.25\tLS\t0.25\tRS\t0.25\n";
  std::size_t const at = second.find(oldLine);
  REQUIRE(at != std::string::npos);
  second.replace(at, oldLine.size(),
                 "m\tT\tL\t0.5\tR\t0.5\tLS\t0.5\tRS\t0.5\n");
  RenderUtils::IRendererConfiguration *config2 =
      RenderUtils::IRendererConfigurationFile::FromBuffer(second.data());
  REQUIRE(config2 != nullptr);

  Fixture first;
  vbapRendererExtendedSource const before = RenderWithTopGain(first.Renderer());
  CHECK(Matches(before.renderedChannelGains_,
                HandDownmix(before.renderedSpeakerGains_, 0.25f)));

  // A renderer is configured once: the second configuration is refused and
  // the downmix stays the first one's, not a mix of the two.
  CHECK(first.Renderer().InitWithConfig(config2) == kVBAPAlreadyInitError);
  vbapRendererExtendedSource const after = RenderWithTopGain(first.Renderer());
  CHECK(Matches(after.renderedChannelGains_,
                HandDownmix(after.renderedSpeakerGains_, 0.25f)));

  // A renderer initialised with the second configuration follows it, and the
  // two configurations do give different gains (negative control).
  VBAPRenderer renderer2;
  REQUIRE(renderer2.InitWithConfig(config2) == kVBAPNoError);
  vbapRendererExtendedSource const other = RenderWithTopGain(renderer2);
  CHECK(Matches(other.renderedChannelGains_,
                HandDownmix(other.renderedSpeakerGains_, 0.5f)));
  CHECK_FALSE(Matches(other.renderedChannelGains_,
                      HandDownmix(other.renderedSpeakerGains_, 0.25f)));
  delete config2;
}
