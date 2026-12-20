// ChannelGainsProcessorMT: a channel with a zero gain is skipped (no ramp,
// product, lock or sum) and the gain state it leaves is the one the full path
// would leave.

#include <algorithm>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/catch_message.hpp>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessor.h"
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessorMT.h"

using namespace IABGAINSPROC;

namespace {

const uint32_t kSamples = 250;
const uint32_t kChannels = 4;

struct Fixture {
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  std::vector<float> input;
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  std::vector<std::vector<float>> output;
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  float *outputPointers[kChannels];
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  ChannelGainsProcessorMT processor;

  Fixture()
      : input(kSamples),
        output(kChannels, std::vector<float>(kSamples, 0.25f)) {
    for (uint32_t s = 0; s < kSamples; ++s) {
      input[s] = 0.001f * static_cast<float>(s + 1);
    }
    for (uint32_t c = 0; c < kChannels; ++c) {
      outputPointers[c] = output[c].data();
    }
  }
};

TEST_CASE("ChannelGainsProcessorMT.ZeroGainsWithoutSmoothing") {
  Fixture f;
  EntityPastChannelGains state;
  std::vector<float> gains = {0.0f, 0.5f, 0.0f, 2.0f};
  // Output buffers are not initialised, so a skipped channel must leave its
  // 0.25 untouched and the others add to it.
  REQUIRE((kGainsProcNoError) ==
          (f.processor.ApplyChannelGains(1, state, f.input.data(), kSamples,
                                         f.outputPointers, kChannels, false,
                                         gains, false)));
  for (uint32_t s = 0; s < kSamples; ++s) {
    CHECK((0.25f) == (f.output[0][s]));
    CHECK((0.25f + f.input[s] * 0.5f) == (f.output[1][s]));
    CHECK((0.25f) == (f.output[2][s]));
    CHECK((0.25f + f.input[s] * 2.0f) == (f.output[3][s]));
  }
  CHECK((gains) == (state.channelGains_));
  CHECK((state.touched_));
  CHECK((state.gainsValid_));
}

TEST_CASE("ChannelGainsProcessorMT.SilentChannelsWithSmoothing") {
  Fixture f;
  EntityPastChannelGains state;
  state.channelGains_ = {0.0f, 0.0f, 1.0f, 0.0f};
  state.gainsValid_ = true;
  state.touched_ = false;
  std::vector<float> const target = {0.0f, 0.5f, 1.0f, 0.0f};
  REQUIRE((kGainsProcNoError) ==
          (f.processor.ApplyChannelGains(1, state, f.input.data(), kSamples,
                                         f.outputPointers, kChannels, true,
                                         target, true)));
  for (uint32_t s = 0; s < kSamples; ++s) {
    CHECK((0.0f) == (f.output[0][s]));       // silent before and after: nothing
                                             // added, output initialised to 0
    CHECK((f.input[s]) == (f.output[2][s])); // unchanged gain 1
    CHECK((0.0f) == (f.output[3][s]));
  }
  CHECK_THAT(static_cast<float>(f.output[1][kSamples - 1]),
             Catch::Matchers::WithinULP(
                 static_cast<float>(0.5f * f.input[kSamples - 1]),
                 4)); // the ramp reaches its target
  CHECK((0.0f) == (state.channelGains_[0]));
  CHECK((0.0f) == (state.channelGains_[3]));
  CHECK_THAT(static_cast<float>(state.channelGains_[1]),
             Catch::Matchers::WithinULP(static_cast<float>(0.5f), 4));
  CHECK((state.touched_));
  CHECK((state.gainsValid_));
}

// The smoothing algorithm in double, written from its description: the first
// gain is one slope step past the current one, a ramp to the target over the
// ramp period (480 samples when the slope is capped, else the sub-block up to
// 4800), then the target. Returns the gain of the last sample.
double ReferenceSmoothedChannel(double current, double target,
                                const std::vector<float> &input,
                                uint32_t samples, std::vector<double> &output) {
  uint32_t const initRamp =
      samples < MAX_RAMP_SAMPLES ? samples : MAX_RAMP_SAMPLES;
  float const slopeF =
      (static_cast<float>(target) - static_cast<float>(current)) /
      static_cast<float>(initRamp);
  uint32_t ramp = initRamp;
  float slope = slopeF;
  if (slopeF > MAX_SLOPE) {
    slope = MAX_SLOPE;
    ramp = RAMP_SAMPLE_MAX_SLOPE;
  } else if (slopeF < -MAX_SLOPE) {
    slope = -MAX_SLOPE;
    ramp = RAMP_SAMPLE_MAX_SLOPE;
  } else if (slopeF == 0.0f) {
    ramp = 0;
  }

  double const first = static_cast<float>(current) + slope;
  double last = target;
  for (uint32_t s = 0; s < samples; ++s) {
    double gain = target;
    if (s < ramp) {
      gain = ramp >= 2 ? first + (target - first) * s / (ramp - 1) : first;
    }
    output[s] += input[s] * gain;
    last = gain;
  }
  return last;
}

// Ramps up, down, capped (longer than the sub-block), shorter than the
// sub-block, from and to zero, and a channel whose gain does not change while
// another one does, over three sub-blocks in a row: the output and the gain
// state stay within float rounding of the reference.
TEST_CASE("ChannelGainsProcessorMT.SmoothingMatchesTheReference") {
  std::vector<float> const starts = {0.0f, 0.9f, 0.2f, 0.7f, 0.3f, 1.0f};
  std::vector<float> const targets = {0.8f, 0.1f, 0.25f, 0.0f, 0.3f, 0.95f};
  uint32_t const channels = static_cast<uint32_t>(starts.size());

  for (uint32_t const samples : {250u, 2000u}) {
    ChannelGainsProcessorMT processor;
    std::vector<float> input(samples);
    std::vector<std::vector<float>> output(channels,
                                           std::vector<float>(samples, 0.0f));
    std::vector<std::vector<double>> reference(
        channels, std::vector<double>(samples, 0.0));
    std::vector<float *> pointers(channels);
    std::vector<double> referenceGains(starts.begin(), starts.end());

    EntityPastChannelGains state;
    state.channelGains_ = starts;
    state.gainsValid_ = true;

    for (uint32_t block = 0; block < 3; ++block) {
      for (uint32_t s = 0; s < samples; ++s) {
        input[s] =
            std::sin(0.01f * static_cast<float>(s + block * samples)) * 0.8f;
      }
      for (uint32_t c = 0; c < channels; ++c) {
        std::fill(output[c].begin(), output[c].end(), 0.0f);
        std::fill(reference[c].begin(), reference[c].end(), 0.0);
        pointers[c] = output[c].data();
        referenceGains[c] = ReferenceSmoothedChannel(
            referenceGains[c], targets[c], input, samples, reference[c]);
      }

      REQUIRE((kGainsProcNoError) ==
              (processor.ApplyChannelGains(1, state, input.data(), samples,
                                           pointers.data(), channels, false,
                                           targets, true)));

      for (uint32_t c = 0; c < channels; ++c) {
        for (uint32_t s = 0; s < samples; ++s) {
          INFO("samples " << samples << " block " << block << " channel " << c
                          << " sample " << s);
          REQUIRE_THAT(static_cast<double>(reference[c][s]),
                       Catch::Matchers::WithinAbs(
                           static_cast<double>(output[c][s]), 2e-6));
        }
        INFO("channel " << c << " block " << block);
        CHECK_THAT(static_cast<double>(referenceGains[c]),
                   Catch::Matchers::WithinAbs(
                       static_cast<double>(state.channelGains_[c]), 2e-6));
      }
    }
  }
}

// The gain ramp lasts 10 ms at both rates: a gain change from 0 to 1 over a
// 250 sample block is capped at 1/480 per sample at 48 kHz (factor 1) and at
// 1/960 per sample at 96 kHz (factor 2). By hand, the first gain is one step
// past the start, so sample k of the block carries the gain (k + 1) / 480 or
// (k + 1) / 960, and the block ends at 250 / 480 or 250 / 960.
TEST_CASE("ChannelGainsProcessorMT.SampleRateFactorSetsTheRampLength") {
  for (uint32_t const factor : {1u, 2u}) {
    ChannelGainsProcessorMT processor;
    processor.SetSampleRateFactor(factor);
    std::vector<float> const input(kSamples, 1.0f);
    std::vector<float> output(kSamples, 0.0f);
    float *pointers[1] = {output.data()};
    EntityPastChannelGains state;
    state.channelGains_ = {0.0f};
    state.gainsValid_ = true;
    std::vector<float> const target = {1.0f};
    REQUIRE((kGainsProcNoError) ==
            (processor.ApplyChannelGains(1, state, input.data(), kSamples,
                                         pointers, 1, false, target, true)));
    double const rampSamples = 480.0 * factor;
    for (uint32_t s = 0; s < kSamples; ++s) {
      INFO("factor " << factor << " sample " << s);
      CHECK_THAT(static_cast<double>(output[s]),
                 Catch::Matchers::WithinAbs((s + 1) / rampSamples, 2e-6));
    }
    CHECK_THAT(static_cast<double>(state.channelGains_[0]),
               Catch::Matchers::WithinAbs(kSamples / rampSamples, 2e-6));
    // Negative control: the ramp of the other rate is not what was applied.
    double const otherRamp = 480.0 * (3 - factor);
    CHECK(std::fabs(static_cast<double>(output[kSamples - 1]) -
                    kSamples / otherRamp) > 0.2);
  }
}

// The fused ramp, product and sum on the Apple path, for each way the ramp
// period relates to the block: no ramp (0), one sample (1), as long as the
// block, longer than the block, shorter than the block. Ramp period and slope
// are worked out by hand per case (the slope is capped at 1/480 per sample, so
// a ramp is 480 samples when the change is larger, else the block length). The
// reference is plain arrays: gain per sample, times the input, added to what
// the output held.
struct RampCase {
  const char *name_;
  uint32_t count_;
  float current_;
  float target_;
  float slope_;
  uint32_t ramp_;
};

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
std::vector<double> ReferenceRampOutput(const RampCase &c,
                                        const std::vector<float> &input,
                                        float current, float target,
                                        double base, double &lastGain) {
  double const first = static_cast<double>(current) + c.slope_;
  std::vector<double> out(c.count_);
  for (uint32_t s = 0; s < c.count_; ++s) {
    double gain = target;
    if (s < c.ramp_) {
      gain =
          c.ramp_ >= 2 ? first + (target - first) * s / (c.ramp_ - 1) : first;
    }
    out[s] = base + static_cast<double>(input[s]) * gain;
    lastGain = gain;
  }
  return out;
}
// NOLINTEND(bugprone-easily-swappable-parameters)

double MaxDifference(const std::vector<double> &a,
                     const std::vector<float> &b) {
  double worst = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    worst = std::max(worst, std::fabs(a[i] - static_cast<double>(b[i])));
  }
  return worst;
}

TEST_CASE("ChannelGainsProcessorMT.FusedRampMatchesAHandReference") {
  std::vector<RampCase> const cases = {
      {"no ramp", 250, 0.5f, 0.5f, 0.0f, 0},
      {"one sample ramp", 1, 0.3f, 0.3004f, 0.0004f, 1},
      {"ramp as long as the block", 250, 0.2f, 0.3f, 0.0004f, 250},
      {"ramp longer than the block", 250, 0.0f, 1.0f, 1.0f / 480.0f, 480},
      {"ramp shorter than the block", 2000, 0.0f, 5.0f, 1.0f / 480.0f, 480},
  };
  double const base = 0.25;
  for (const RampCase &c : cases) {
    ChannelGainsProcessorMT processor;
    std::vector<float> input(c.count_);
    for (uint32_t s = 0; s < c.count_; ++s) {
      input[s] = 0.5f + 0.3f * std::sin(0.05f * static_cast<float>(s));
    }
    // Channel 0 is the one checked; channel 1 changes its gain, so smoothing is
    // on even where channel 0 keeps its gain.
    std::vector<std::vector<float>> output(
        2, std::vector<float>(c.count_, static_cast<float>(base)));
    float *pointers[2] = {output[0].data(), output[1].data()};
    EntityPastChannelGains state;
    state.channelGains_ = {c.current_, 0.2f};
    state.gainsValid_ = true;
    std::vector<float> const target = {c.target_, 0.6f};
    INFO(c.name_);
    REQUIRE((kGainsProcNoError) ==
            (processor.ApplyChannelGains(1, state, input.data(), c.count_,
                                         pointers, 2, false, target, true)));

    double last = 0.0;
    std::vector<double> const reference =
        ReferenceRampOutput(c, input, c.current_, c.target_, base, last);
    CHECK(MaxDifference(reference, output[0]) <= 1e-5);
    CHECK_THAT(static_cast<double>(state.channelGains_[0]),
               Catch::Matchers::WithinAbs(last, 1e-6));
    if (c.ramp_ == c.count_) {
      // The ramp ends with the block: the last gain is the target itself
      CHECK((c.target_) == (state.channelGains_[0]));
    }

    // Negative control: a reference with another current and target is not
    // what was produced.
    double ignored = 0.0;
    std::vector<double> const wrong = ReferenceRampOutput(
        c, input, c.current_ + 0.01f, c.target_ + 0.01f, base, ignored);
    CHECK(MaxDifference(wrong, output[0]) > 1e-4);
  }
}

} // namespace
