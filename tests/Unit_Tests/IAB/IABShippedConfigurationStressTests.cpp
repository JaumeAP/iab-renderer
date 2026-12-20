// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Stress unit tests on every loudspeaker configuration shipped in
// configurations/: many objects, each with its own signal, all moving along
// their own path in every sub-block of every frame.
//  - The object limit: ST 2098-2 caps MaxRendered at 128 objects at 48 kHz and
//    at 64 at 96 kHz (kIABMaxRenderedLimit48000Hz and
//    kIABMaxRenderedLimit96000Hz in src/lib/common/IABConstants.h). The
//    renderers do not enforce the cap themselves; the tests use the caps.
//  - Object i is a sine of amplitude 0.1 + 0.3 * (i % 5) / 4 at 200 + 37 * i
//    Hz, so no two objects are coherent over a frame.
//  - The acceptance bounds below (1.01 times the sum of the amplitudes, the
//    energy within 1/10 to 4 times the input) are sanity bounds: they catch
//    silence, runaway gain and NaN, not a small error in the panning. The
//    tight check is the comparison of the single-thread output with the
//    multi-thread output (see Renderer agreement).
//  - Output bound: VBAP gains are non-negative and their squares add up to 1
//    for an object, so no gain is above 1, and a gain ramp between two such
//    sets stays at or below 1. An output sample is therefore at most the sum
//    of the object amplitudes, 1 percent and 1e-4 of slack for the 24-bit PCM
//    rounding.
//  - Energy: a gain set of squared sum 1 ramped linearly to another one (all
//    gains non-negative, so their dot product is not negative) has squared
//    sum of at least 1/2 at the middle of the ramp and 1 at the ends, so each
//    object keeps at least half of its input energy. The cross terms between
//    objects that share an output channel are small and of either sign for
//    sines of different frequency but can add up, so the test only asks for
//    the total output energy over all frames to be within 1/10 to 4 times the
//    total input energy.
//  - Renderer agreement: the renderers add the objects in different orders,
//    and a float sum of n terms of magnitude below B is off by at most about
//    n * 2^-23 * B, so the single-thread and multi-thread outputs must agree
//    within that.
//  - Negative controls: silent input gives exactly 0 output on every renderer,
//    and the output check rejects an output that is scaled to 0, scaled up or
//    not finite.
// The basic tests are in IABShippedConfigurationTests.cpp; what both share is
// in IABShippedConfigurationSupport.h. The directory of the files is
// IAB_TEST_CONFIGURATIONS_DIR.
// The tests of this file and of the basic file are optional in CTest: the
// files are always built, and the tests are registered with CTest only when
// configured with -DIAB_SHIPPED_CONFIG_TESTS=ON. Run them with
//   cmake -DIAB_SHIPPED_CONFIG_TESTS=ON <source>; cmake --build <build>;
//   ctest --test-dir <build> -R ShippedConfiguration

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "IABShippedConfigurationSupport.h"
#include "selfcheck_format.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace SMPTE::ImmersiveAudioBitstream;
using namespace IABShippedTest;

namespace {

using FramePtr =
    std::unique_ptr<IABFrameInterface, void (*)(IABFrameInterface *)>;

struct StressSpec {
  uint32_t objects;
  IABSampleRateType rate;
  uint32_t frameSamples;
  uint32_t frames;
  float gain;
  double signalScale;
};

double const kPi = 3.14159265358979323846;

double Amplitude(uint32_t iObject) {
  return 0.1 + 0.3 * static_cast<double>(iObject % 5) / 4.0;
}

double StressSample(StressSpec const &iSpec, uint32_t iObject,
                    uint64_t iIndex) {
  double const rate = iSpec.rate == kIABSampleRate_96000Hz ? 96000.0 : 48000.0;
  double const frequency = 200.0 + 37.0 * static_cast<double>(iObject);
  return iSpec.signalScale * Amplitude(iObject) *
         std::sin(2.0 * kPi * frequency * static_cast<double>(iIndex) / rate);
}

// The position of an object in the global sub-block iBlock of iTotal: a
// sweep that differs per object (own speed and phase on each axis).
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
Position StressPosition(uint32_t iObject, uint32_t iBlock, uint32_t iTotal) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  double const t = static_cast<double>(iBlock) / static_cast<double>(iTotal);
  double const o = static_cast<double>(iObject);
  double const x =
      0.5 + 0.5 * std::sin(2.0 * kPi * ((1.0 + iObject % 7) * t + o / 16.0));
  double const y =
      0.5 +
      0.5 * std::sin(2.0 * kPi * ((1.0 + iObject % 5) * 0.7 * t + 0.13 * o));
  double const z =
      0.25 + 0.25 * std::sin(2.0 * kPi * ((1.0 + iObject % 3) * t + 0.31 * o));
  return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
}

IABFrameInterface *BuildStressFrame(StressSpec const &iSpec,
                                    uint32_t iFrameIndex) {
  std::vector<IABElement *> elements;
  elements.reserve(std::size_t{2} * iSpec.objects);
  std::vector<IABElement *> objects;
  objects.reserve(iSpec.objects);
  uint32_t const total = iSpec.frames * kSubBlocks;
  std::vector<int32_t> pcm(iSpec.frameSamples);
  for (uint32_t o = 0; o < iSpec.objects; ++o) {
    for (uint32_t s = 0; s < iSpec.frameSamples; ++s) {
      uint64_t const index =
          uint64_t{iFrameIndex} * iSpec.frameSamples + uint64_t{s};
      pcm[s] =
          static_cast<int32_t>(StressSample(iSpec, o, index) * 8388607.0) * 256;
    }
    elements.push_back(MakePCM(o + 1, iSpec.rate, pcm));

    std::vector<Position> positions;
    positions.reserve(kSubBlocks);
    for (uint32_t s = 0; s < kSubBlocks; ++s) {
      positions.push_back(
          StressPosition(o, iFrameIndex * kSubBlocks + s, total));
    }
    objects.push_back(MakeObject(1000 + o, o + 1, positions, iSpec.gain));
  }
  elements.insert(elements.end(), objects.begin(), objects.end());
  return MakeFrame(iSpec.rate, iSpec.objects, elements);
}

std::vector<FramePtr> BuildStressFrames(StressSpec const &iSpec) {
  std::vector<FramePtr> frames;
  frames.reserve(iSpec.frames);
  for (uint32_t f = 0; f < iSpec.frames; ++f) {
    frames.emplace_back(BuildStressFrame(iSpec, f), &IABFrameInterface::Delete);
  }
  return frames;
}

// The output of a run: one flat channel-major buffer per frame.
using StressOutput = std::vector<std::vector<float>>;

// iPool is the thread pool size of the multi-thread renderer (not used by the
// single-thread one).
StressOutput RunStress(Kind iKind, uint32_t iPool, std::string const &iText,
                       std::vector<FramePtr> const &iFrames,
                       uint32_t iOutSamples) {
  TestRenderer renderer = TestRenderer::Create(iKind, iPool, iText);
  uint32_t const outputs = renderer.OutputChannelCount();
  StressOutput output;
  output.reserve(iFrames.size());
  std::vector<float> flat(std::size_t{outputs} * iOutSamples, 0.0f);
  std::vector<float *> pointers;
  pointers.reserve(outputs);
  for (uint32_t c = 0; c < outputs; ++c) {
    pointers.push_back(flat.data() + std::size_t{c} * iOutSamples);
  }
  for (FramePtr const &frame : iFrames) {
    IABRenderedOutputSampleCountType rendered = 0;
    REQUIRE((kIABNoError) ==
            (renderer.Render(*frame, pointers, iOutSamples, rendered)));
    if (iKind == Kind::SingleThread) {
      REQUIRE((rendered) == (iOutSamples));
    }
    output.push_back(flat);
  }
  return output;
}

double SumOfAmplitudes(StressSpec const &iSpec) {
  double sum = 0;
  for (uint32_t o = 0; o < iSpec.objects; ++o) {
    sum += Amplitude(o) * iSpec.signalScale;
  }
  return sum;
}

double InputEnergy(StressSpec const &iSpec) {
  double energy = 0;
  for (uint32_t f = 0; f < iSpec.frames; ++f) {
    for (uint32_t o = 0; o < iSpec.objects; ++o) {
      for (uint32_t s = 0; s < iSpec.frameSamples; ++s) {
        double const v = StressSample(
            iSpec, o, uint64_t{f} * iSpec.frameSamples + uint64_t{s});
        energy += v * v;
      }
    }
  }
  return energy;
}

// What the check of a stress output measured, and what it asks of it. The
// members are plain measurements that EvaluateStress fills in one by one.
// NOLINTBEGIN(misc-non-private-member-variables-in-classes)
struct StressVerdict {
  bool finite = true;
  double peak = 0;
  double bound = 0;
  double energy = 0;
  double inputEnergy = 0;

  bool PeakWithinBound() const { return peak <= bound; }
  bool PeakNotZero() const { return peak > 0.0; }
  bool EnergyNotBelowTenth() const { return energy >= 0.1 * inputEnergy; }
  bool EnergyNotAboveFourTimes() const { return energy <= 4.0 * inputEnergy; }

  // Every check of the verdict with its name: Accepts() and the CHECKs of
  // CheckStressOutput both run over this one list.
  using NamedCheck = std::pair<char const *, bool>;
  std::array<NamedCheck, 5> Checks() const {
    return {
        {{"finite", finite},
         {"peak within the bound", PeakWithinBound()},
         {"peak not zero", PeakNotZero()},
         {"energy not below 1/10 of the input", EnergyNotBelowTenth()},
         {"energy not above 4 times the input", EnergyNotAboveFourTimes()}}};
  }
  bool Accepts() const {
    std::array<NamedCheck, 5> const checks = Checks();
    return std::all_of(checks.begin(), checks.end(),
                       [](NamedCheck const &iCheck) { return iCheck.second; });
  }
};
// NOLINTEND(misc-non-private-member-variables-in-classes)

// Finite samples, none above the bound, and the energy within 1/10 to 4 times
// the input energy.
StressVerdict EvaluateStress(StressOutput const &iOutput,
                             StressSpec const &iSpec, double iInputEnergy) {
  StressVerdict verdict;
  verdict.bound = 1.01 * SumOfAmplitudes(iSpec) + 1e-4;
  verdict.inputEnergy = iInputEnergy;
  for (std::vector<float> const &frame : iOutput) {
    for (float const v : frame) {
      verdict.finite = verdict.finite && std::isfinite(v);
      verdict.peak = std::max(verdict.peak, std::fabs(static_cast<double>(v)));
      verdict.energy += static_cast<double>(v) * static_cast<double>(v);
    }
  }
  return verdict;
}

void CheckStressOutput(StressOutput const &iOutput, StressSpec const &iSpec,
                       double iInputEnergy, char const *iLabel) {
  StressVerdict const verdict = EvaluateStress(iOutput, iSpec, iInputEnergy);
  INFO(SelfcheckFormat("%s", iLabel));
  for (StressVerdict::NamedCheck const &check : verdict.Checks()) {
    INFO(check.first);
    CHECK(check.second);
  }
}

double MaxAbsDifference(StressOutput const &iA, StressOutput const &iB) {
  REQUIRE((iA.size()) == (iB.size()));
  double difference = 0;
  for (std::size_t f = 0; f < iA.size(); ++f) {
    REQUIRE((iA[f].size()) == (iB[f].size()));
    for (std::size_t s = 0; s < iA[f].size(); ++s) {
      difference =
          std::max(difference, std::fabs(static_cast<double>(iA[f][s]) -
                                         static_cast<double>(iB[f][s])));
    }
  }
  return difference;
}

// The largest magnitude of an output; the output must hold samples.
double MaxAbs(StressOutput const &iOutput) {
  REQUIRE_FALSE(iOutput.empty());
  double peak = 0;
  for (std::vector<float> const &frame : iOutput) {
    REQUIRE_FALSE(frame.empty());
    for (float const v : frame) {
      peak = std::max(peak, std::fabs(static_cast<double>(v)));
    }
  }
  return peak;
}

// A spec with its frames and the energy of its input, built once.
struct StressFixture {
  StressSpec spec;
  std::vector<FramePtr> frames;
  double inputEnergy;
};

StressFixture MakeStressFixture(StressSpec const &iSpec) {
  return {iSpec, BuildStressFrames(iSpec), InputEnergy(iSpec)};
}

// The thread pool sizes the multi-thread renderer is run with.
std::array<uint32_t, 4> const kPools = {1, 2, 4, 8};
// The pool size of the controls.
uint32_t const kControlPool = 2;

// Calls iFn with the text of each shipped configuration file.
template <typename Fn> void ForEachShipped(Fn iFn) {
  for (ShippedConfig const &shipped : kShipped) {
    INFO(SelfcheckFormat("%s", shipped.baseName));
    iFn(LoadConfigText(shipped.baseName));
  }
}

// Calls iFn with each pool size of kPools.
template <typename Fn> void ForEachPool(Fn iFn) {
  for (uint32_t const pool : kPools) {
    INFO(SelfcheckFormat("pool %u", pool));
    iFn(pool);
  }
}

// Renders the frames of iFixture with every shipped configuration: on the
// single-thread renderer, then (when kHasMultiThread) on the multi-thread
// renderer of iMultiKind with every pool size, twice, requiring the two runs to
// be equal. With Kind::MultiThread the multi-thread output must also agree
// with the single-thread one within the float sum tolerance; the native 96 kHz
// renderer (Kind::MultiThreadNative96) has no single-thread output to compare
// with, and is not rendered on a single-thread renderer.
void RunStressCase(StressFixture const &iFixture, Kind iMultiKind,
                   char const *iLabel) {
  StressSpec const &spec = iFixture.spec;
  REQUIRE((iFixture.inputEnergy) > (0.0));
  bool const compare = iMultiKind == Kind::MultiThread;
  double const tolerance = static_cast<double>(spec.objects) *
                           std::ldexp(1.0, -23) * 1.01 * SumOfAmplitudes(spec);
  ForEachShipped([&](std::string const &iText) {
    INFO(SelfcheckFormat("%s, %u objects", iLabel, spec.objects));
    StressOutput single;
    if (compare) {
      single = RunStress(Kind::SingleThread, 0, iText, iFixture.frames,
                         spec.frameSamples);
      CheckStressOutput(single, spec, iFixture.inputEnergy, "single-thread");
    }
    if (!kHasMultiThread) {
      return;
    }
    ForEachPool([&](uint32_t iPool) {
      StressOutput const first = RunStress(iMultiKind, iPool, iText,
                                           iFixture.frames, spec.frameSamples);
      StressOutput const second = RunStress(iMultiKind, iPool, iText,
                                            iFixture.frames, spec.frameSamples);
      CheckStressOutput(first, spec, iFixture.inputEnergy, iLabel);
      CHECK((first) == (second));
      if (compare) {
        CHECK((MaxAbsDifference(single, first)) <= (tolerance));
      }
    });
  });
}

} // namespace

TEST_CASE("IABShippedConfigurationStressTests: "
          "Stress64MovingObjectsOnEveryConfiguration") {
  RunStressCase(
      MakeStressFixture({64, kIABSampleRate_48000Hz, 2000, 24, 1.0f, 1.0}),
      Kind::MultiThread, "multi-thread");
}

TEST_CASE("IABShippedConfigurationStressTests: "
          "Stress128MovingObjectsOnEveryConfiguration") {
  RunStressCase(
      MakeStressFixture({128, kIABSampleRate_48000Hz, 2000, 24, 1.0f, 1.0}),
      Kind::MultiThread, "multi-thread");
}

TEST_CASE("IABShippedConfigurationStressTests: "
          "StressNative96kHzMovingObjectsOnEveryConfiguration") {
  if (!kHasMultiThread) {
    SKIP("multi-thread renderer not built");
  }
  // 64 objects: the cap at 96 kHz.
  RunStressCase(
      MakeStressFixture({64, kIABSampleRate_96000Hz, 4000, 24, 1.0f, 1.0}),
      Kind::MultiThreadNative96, "multi-thread native 96 kHz");
}

TEST_CASE("IABShippedConfigurationStressTests: "
          "StressNegativeControlSilentInputGivesExactlyZeroOutput") {
  // The same moving objects with every gain 0, then with every sample 0: the
  // output is exactly 0, on every renderer, so the checks above do not pass
  // on a renderer that makes noise of its own.
  StressFixture const zeroGain =
      MakeStressFixture({64, kIABSampleRate_48000Hz, 2000, 4, 0.0f, 1.0});
  StressFixture const zeroSignal =
      MakeStressFixture({64, kIABSampleRate_48000Hz, 2000, 4, 1.0f, 0.0});
  uint32_t const samples = zeroGain.spec.frameSamples;
  ForEachShipped([&](std::string const &iText) {
    StressOutput const zeroGainOut =
        RunStress(Kind::SingleThread, 0, iText, zeroGain.frames, samples);
    StressOutput const zeroSignalOut =
        RunStress(Kind::SingleThread, 0, iText, zeroSignal.frames, samples);
    CHECK((MaxAbs(zeroGainOut)) == (0.0));
    CHECK((MaxAbs(zeroSignalOut)) == (0.0));
    if (kHasMultiThread) {
      StressOutput const mtGain = RunStress(Kind::MultiThread, kControlPool,
                                            iText, zeroGain.frames, samples);
      StressOutput const mtSignal = RunStress(
          Kind::MultiThread, kControlPool, iText, zeroSignal.frames, samples);
      CHECK((MaxAbsDifference(mtGain, zeroGainOut)) == (0.0));
      CHECK((MaxAbsDifference(mtSignal, zeroSignalOut)) == (0.0));
    }
  });
}

TEST_CASE("IABShippedConfigurationStressTests: "
          "StressNegativeControlTheOutputCheckRejectsAWrongOutput") {
  // A real output passes the check; the same output scaled to 0, scaled up
  // far above the bound, or with one sample not finite is rejected.
  StressFixture const fixture =
      MakeStressFixture({64, kIABSampleRate_48000Hz, 2000, 24, 1.0f, 1.0});
  StressSpec const &spec = fixture.spec;
  double const inputEnergy = fixture.inputEnergy;
  REQUIRE((inputEnergy) > (0.0));
  StressOutput const real =
      RunStress(Kind::SingleThread, 0, LoadConfigText(kShipped[0].baseName),
                fixture.frames, spec.frameSamples);
  REQUIRE((MaxAbs(real)) > (0.0));
  CHECK(EvaluateStress(real, spec, inputEnergy).Accepts());

  StressOutput scaled = real;
  for (std::vector<float> &frame : scaled) {
    for (float &v : frame) {
      v *= 0.0f;
    }
  }
  StressVerdict const zero = EvaluateStress(scaled, spec, inputEnergy);
  CHECK_FALSE(zero.Accepts());
  CHECK_FALSE(zero.PeakNotZero());

  scaled = real;
  for (std::vector<float> &frame : scaled) {
    for (float &v : frame) {
      v *= 1000.0f;
    }
  }
  StressVerdict const loud = EvaluateStress(scaled, spec, inputEnergy);
  CHECK_FALSE(loud.Accepts());
  CHECK_FALSE(loud.PeakWithinBound());
  CHECK_FALSE(loud.EnergyNotAboveFourTimes());

  scaled = real;
  scaled[0][0] = std::numeric_limits<float>::quiet_NaN();
  StressVerdict const notFinite = EvaluateStress(scaled, spec, inputEnergy);
  CHECK_FALSE(notFinite.Accepts());
  CHECK_FALSE(notFinite.finite);
}
