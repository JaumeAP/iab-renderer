// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Basic unit tests that load every loudspeaker configuration shipped in
// configurations/ and render one-object frames with it:
//  - the output channel count of the renderer equals the number of speaker
//    lines of the file that have a channel number (a "*" is a speaker without
//    an output channel), counted here by a small parser of the file text, and
//    a literal count per file;
//  - an object at the front-left corner of the room sounds in the L speaker
//    only, at the centre of the front wall in the C speaker only (L and R at
//    1/sqrt(2) each when the layout has no C), at the front-right corner in
//    the R speaker only; every other channel is exactly 0. The speakers are
//    found by their names in the file;
//  - the same holds on the single-thread renderer at 48 kHz and at 96 kHz
//    (rendered to 48 kHz), and on the multi-thread renderer at 48 kHz and at
//    native 96 kHz.
// The stress tests with many moving objects are in
// IABShippedConfigurationStressTests.cpp; what both share is in
// IABShippedConfigurationSupport.h. The directory of the files is
// IAB_TEST_CONFIGURATIONS_DIR.
// The tests of this file and of the stress file are optional in CTest: the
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
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

using namespace SMPTE::ImmersiveAudioBitstream;
using namespace IABShippedTest;

namespace {

uint32_t const kFrames = 3;
// The samples of a 48 kHz frame at 24 fps (a 96 kHz frame has twice as many).
uint32_t const kFrameSamples48 = 2000;
// The thread pool size of the multi-thread renderer in these tests.
uint32_t const kPool = 2;
float const kLevel = 0.5f;
// The 24-bit PCM quantization and the float gain maths stay far below this.
double const kLevelTolerance = 1e-5;
// A speaker that must be silent. The 11.1HT array leaks 3e-8 (one float
// rounding step of the VBAP gain maths, 6e-8 of the level) into C from a
// corner object; every other layout gives exactly 0. 1e-6 is still 5e5 times
// below the level of a speaker that carries the object.
double const kSilenceTolerance = 1e-6;

// The speakers of a configuration file that have an output channel, read from
// the file text: a line "s name channel theta phi ..." with a numeric channel.
struct FileSpeakers {
  std::size_t count = 0;
  std::map<std::string, std::size_t> indexByName;
  std::set<std::size_t> indices;
};

FileSpeakers ParseSpeakers(std::string const &iText) {
  FileSpeakers speakers;
  std::istringstream lines(iText);
  std::string line;
  while (std::getline(lines, line)) {
    std::istringstream words(line);
    std::string tag, name, channel;
    words >> tag >> name >> channel;
    if (tag != "s" || channel.empty() || channel == "*") {
      continue;
    }
    std::size_t number = 0;
    char const *const end = channel.data() + channel.size();
    std::from_chars_result const parsed =
        std::from_chars(channel.data(), end, number);
    INFO("speaker " << name << ": the channel field \"" << channel
                    << "\" is not a channel number or \"*\"");
    REQUIRE((parsed.ec) == (std::errc()));
    REQUIRE(parsed.ptr == end);
    speakers.count++;
    speakers.indexByName[name] = number;
    speakers.indices.insert(number);
  }
  // The channel numbers of a file may skip values (IAB_c5.1.array has none for
  // 5 and 6): the output order is the order of the numbers, so the output
  // index of a speaker is the rank of its number.
  for (auto &entry : speakers.indexByName) {
    entry.second = static_cast<std::size_t>(std::distance(
        speakers.indices.begin(), speakers.indices.find(entry.second)));
  }
  return speakers;
}

// A frame with one object of constant level at iPosition, at 24 fps.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
IABFrameInterface *BuildFrame(Position const &iPosition,
                              IABSampleRateType iSampleRate, uint32_t iSamples,
                              IABSampleRateType iPCMRate) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  int32_t const value = static_cast<int32_t>(kLevel * 8388607.0f) * 256;
  std::vector<IABElement *> const elements = {
      MakePCM(1, iPCMRate, std::vector<int32_t>(iSamples, value)),
      MakeObject(2, 1, std::vector<Position>(kSubBlocks, iPosition), 1.0f)};
  return MakeFrame(iSampleRate, 1, elements);
}

using Buffers = std::vector<std::vector<float>>;

// What a render gives back: the channels and the samples rendered per channel.
struct Rendered {
  Buffers buffers;
  std::size_t samples = 0;
};

// Renders kFrames frames of one still object and returns the last one. The
// frames are iSampleRate frames of iFrameSamples samples each.
Rendered Render(Kind iKind, std::string const &iConfigText,
                Position const &iPosition, IABSampleRateType iSampleRate,
                uint32_t iFrameSamples) {
  TestRenderer renderer = TestRenderer::Create(iKind, kPool, iConfigText);
  uint32_t const outputs = renderer.OutputChannelCount();
  // The single-thread renderer renders a 96 kHz frame to 48 kHz: half the
  // samples, and the output buffer count is that of the rendered samples. It
  // takes a PCM element of the rendered sample count (it answers
  // kIABRendererSampleCountMismatchError, 3014, to a 96 kHz PCM element of the
  // 4000 samples of the frame), so the 96 kHz frame carries a 48 kHz PCM
  // element of 2000 samples there.
  bool const downmixed =
      iKind == Kind::SingleThread && iSampleRate == kIABSampleRate_96000Hz;
  uint32_t const outSamples = downmixed ? iFrameSamples / 2 : iFrameSamples;
  IABSampleRateType const pcmRate =
      downmixed ? kIABSampleRate_48000Hz : iSampleRate;

  Rendered result;
  result.buffers = Buffers(outputs, std::vector<float>(outSamples, 0.0f));
  std::vector<float *> pointers;
  pointers.reserve(outputs);
  for (std::vector<float> &buffer : result.buffers) {
    pointers.push_back(buffer.data());
  }

  for (uint32_t f = 0; f < kFrames; ++f) {
    std::unique_ptr<IABFrameInterface, void (*)(IABFrameInterface *)> const
        frame(BuildFrame(iPosition, iSampleRate, outSamples, pcmRate),
              &IABFrameInterface::Delete);
    IABRenderedOutputSampleCountType rendered = 0;
    CHECK((kIABNoError) ==
          (renderer.Render(*frame, pointers, outSamples, rendered)));
    result.samples = rendered;
  }
  return result;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
double MaxDeviation(std::vector<float> const &iBuffer, std::size_t iSamples,
                    double iExpected) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  double deviation = 0;
  for (std::size_t s = 0; s < iSamples; ++s) {
    deviation = std::max(
        deviation, std::fabs(static_cast<double>(iBuffer[s]) - iExpected));
  }
  return deviation;
}

// The expected amplitude factor of each output channel that is not silent;
// every other channel is exactly 0.
using Expectation = std::map<std::size_t, double>;

// The amplitude channel iChannel must have: kLevel times its factor, or 0.
double ExpectedLevel(Expectation const &iExpected, std::size_t iChannel) {
  Expectation::const_iterator const found = iExpected.find(iChannel);
  return found == iExpected.end() ? 0.0
                                  : static_cast<double>(kLevel) * found->second;
}

// How far channel iChannel is from what iExpected asks of it, and the most it
// may be.
double ChannelDeviation(Rendered const &iOutput, std::size_t iSamples,
                        Expectation const &iExpected, std::size_t iChannel) {
  return MaxDeviation(iOutput.buffers[iChannel], iSamples,
                      ExpectedLevel(iExpected, iChannel));
}

double ChannelTolerance(Expectation const &iExpected, std::size_t iChannel) {
  return iExpected.find(iChannel) == iExpected.end() ? kSilenceTolerance
                                                     : kLevelTolerance;
}

void CheckOutput(Rendered const &iOutput, std::size_t iChannels,
                 std::size_t iSamples, Expectation const &iExpected,
                 char const *iLabel) {
  REQUIRE((iOutput.buffers.size()) == (iChannels));
  CHECK((iOutput.samples) == (iSamples));
  for (std::size_t c = 0; c < iOutput.buffers.size(); ++c) {
    INFO(SelfcheckFormat("%s, channel %zu", iLabel, c));
    CHECK((ChannelDeviation(iOutput, iSamples, iExpected, c)) <=
          (ChannelTolerance(iExpected, c)));
  }
}

// Whether every channel of iOutput meets iExpected: the check of CheckOutput
// as a value, for the negative control of the check.
bool OutputMeetsExpectation(Rendered const &iOutput, std::size_t iSamples,
                            Expectation const &iExpected) {
  for (std::size_t c = 0; c < iOutput.buffers.size(); ++c) {
    if (ChannelDeviation(iOutput, iSamples, iExpected, c) >
        ChannelTolerance(iExpected, c)) {
      return false;
    }
  }
  return true;
}

struct Case {
  char const *label;
  Kind kind;
  IABSampleRateType rate;
  uint32_t frameSamples;
  uint32_t renderedSamples;
};

// The renderers and rates a configuration is rendered with.
std::vector<Case> Cases() {
  std::vector<Case> cases = {
      {"single-thread 48 kHz", Kind::SingleThread, kIABSampleRate_48000Hz,
       kFrameSamples48, kFrameSamples48},
      {"single-thread 96 kHz to 48 kHz", Kind::SingleThread,
       kIABSampleRate_96000Hz, 2 * kFrameSamples48, kFrameSamples48},
  };
  if (kHasMultiThread) {
    cases.push_back({"multi-thread 48 kHz", Kind::MultiThread,
                     kIABSampleRate_48000Hz, kFrameSamples48, kFrameSamples48});
    cases.push_back({"multi-thread native 96 kHz", Kind::MultiThreadNative96,
                     kIABSampleRate_96000Hz, 2 * kFrameSamples48,
                     2 * kFrameSamples48});
  }
  return cases;
}

std::size_t IndexOf(FileSpeakers const &iSpeakers, std::string const &iName) {
  std::map<std::string, std::size_t>::const_iterator const found =
      iSpeakers.indexByName.find(iName);
  REQUIRE(found != iSpeakers.indexByName.end());
  return found->second;
}

} // namespace

TEST_CASE("IABShippedConfigurationTests: "
          "EveryConfigurationFileIsInTheTableAndTheTableHasNoOtherFile") {
  std::set<std::string> onDisk;
  std::string const suffix = ".vbap.cfg";
  for (std::filesystem::directory_entry const &entry :
       std::filesystem::directory_iterator(IAB_TEST_CONFIGURATIONS_DIR)) {
    std::string const name = entry.path().filename().string();
    if (name.size() > suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0) {
      onDisk.insert(name);
    }
  }
  std::set<std::string> inTable;
  for (ShippedConfig const &config : kShipped) {
    inTable.insert(std::string(config.baseName) + suffix);
  }
  CHECK((onDisk) == (inTable));
}

TEST_CASE("IABShippedConfigurationTests: "
          "TheOutputChannelCountIsTheNumberOfSpeakersOfTheFile") {
  for (ShippedConfig const &shipped : kShipped) {
    INFO(SelfcheckFormat("configuration %s", shipped.baseName));
    std::string const text = LoadConfigText(shipped.baseName);
    FileSpeakers const speakers = ParseSpeakers(text);
    // Each channel number of the file is used once.
    CHECK((speakers.indices.size()) == (speakers.count));
    // The file text and the literal table agree.
    CHECK((speakers.count) == (shipped.channels));

    CHECK((static_cast<std::size_t>(
              TestRenderer::Create(Kind::SingleThread, kPool, text)
                  .OutputChannelCount())) == (speakers.count));
    if (kHasMultiThread) {
      CHECK((static_cast<std::size_t>(
                TestRenderer::Create(Kind::MultiThread, kPool, text)
                    .OutputChannelCount())) == (speakers.count));
    }
  }
}

TEST_CASE("IABShippedConfigurationTests: "
          "AnObjectAtAFrontCornerOrTheFrontCentreSoundsInThatSpeakerOnly") {
  for (ShippedConfig const &shipped : kShipped) {
    std::string const text = LoadConfigText(shipped.baseName);
    FileSpeakers const speakers = ParseSpeakers(text);
    std::size_t const left = IndexOf(speakers, "L");
    std::size_t const right = IndexOf(speakers, "R");
    bool const hasCentre = speakers.indexByName.count("C") != 0;

    Expectation const leftCorner = {{left, 1.0}};
    Expectation const rightCorner = {{right, 1.0}};
    Expectation centre;
    if (hasCentre) {
      centre[IndexOf(speakers, "C")] = 1.0;
    } else {
      // No C speaker: L and R get equal power-preserving gains.
      centre[left] = std::sqrt(0.5);
      centre[right] = std::sqrt(0.5);
    }

    for (Case const &c : Cases()) {
      std::string const label = std::string(shipped.baseName) + ", " + c.label;
      INFO(SelfcheckFormat("%s", label.c_str()));
      CheckOutput(
          Render(c.kind, text, {0.0f, 0.0f, 0.0f}, c.rate, c.frameSamples),
          shipped.channels, c.renderedSamples, leftCorner, "front-left corner");
      CheckOutput(
          Render(c.kind, text, {0.5f, 0.0f, 0.0f}, c.rate, c.frameSamples),
          shipped.channels, c.renderedSamples, centre, "front centre");
      CheckOutput(
          Render(c.kind, text, {1.0f, 0.0f, 0.0f}, c.rate, c.frameSamples),
          shipped.channels, c.renderedSamples, rightCorner,
          "front-right corner");
    }
  }
}

TEST_CASE("IABShippedConfigurationTests: "
          "AnObjectElsewhereIsNotInTheFrontSpeakersOnly") {
  // Negative control. With more than three channels an object at the back of
  // the room puts energy outside L, C and R. A layout of L and R only has
  // nowhere else to go: an object at a quarter of the front wall sounds in L
  // and R with different levels, so it does not meet the centre expectation.
  for (ShippedConfig const &shipped : kShipped) {
    std::string const text = LoadConfigText(shipped.baseName);
    FileSpeakers const speakers = ParseSpeakers(text);
    std::size_t const left = IndexOf(speakers, "L");
    std::size_t const right = IndexOf(speakers, "R");
    std::size_t const centre =
        speakers.indexByName.count("C") != 0 ? IndexOf(speakers, "C") : left;
    INFO(SelfcheckFormat("configuration %s", shipped.baseName));
    if (shipped.channels > 3) {
      Rendered const back = Render(Kind::SingleThread, text, {0.5f, 1.0f, 0.0f},
                                   kIABSampleRate_48000Hz, kFrameSamples48);
      double outside = 0;
      for (std::size_t c = 0; c < back.buffers.size(); ++c) {
        if (c != left && c != right && c != centre) {
          outside = std::max(
              outside, MaxDeviation(back.buffers[c], kFrameSamples48, 0.0));
        }
      }
      // Real energy outside L, C and R, not a rounding leak.
      CHECK((outside) > (kSilenceTolerance));
    } else {
      Rendered const side =
          Render(Kind::SingleThread, text, {0.25f, 0.0f, 0.0f},
                 kIABSampleRate_48000Hz, kFrameSamples48);
      REQUIRE((side.buffers.size()) == (shipped.channels));
      double const l = MaxDeviation(side.buffers[left], kFrameSamples48, 0.0);
      double const r = MaxDeviation(side.buffers[right], kFrameSamples48, 0.0);
      CHECK((l) > (r));
      CHECK((r) > (0.0));
    }
  }
}

TEST_CASE("IABShippedConfigurationTests: "
          "TheMultiThreadOutputMatchesTheSingleThreadOutputAt48kHz") {
  if (!kHasMultiThread) {
    SKIP("multi-thread renderer not built");
  }
  Position const positions[] = {{0.0f, 0.0f, 0.0f},
                                {0.5f, 0.0f, 0.0f},
                                {1.0f, 0.0f, 0.0f},
                                {0.3f, 0.6f, 0.2f}};
  for (ShippedConfig const &shipped : kShipped) {
    std::string const text = LoadConfigText(shipped.baseName);
    for (Position const &position : positions) {
      Rendered const single = Render(Kind::SingleThread, text, position,
                                     kIABSampleRate_48000Hz, kFrameSamples48);
      Rendered const multi = Render(Kind::MultiThread, text, position,
                                    kIABSampleRate_48000Hz, kFrameSamples48);
      REQUIRE((single.buffers.size()) == (multi.buffers.size()));
      for (std::size_t c = 0; c < single.buffers.size(); ++c) {
        double difference = 0;
        for (std::size_t s = 0; s < kFrameSamples48; ++s) {
          difference = std::max(
              difference, std::fabs(static_cast<double>(single.buffers[c][s]) -
                                    static_cast<double>(multi.buffers[c][s])));
        }
        INFO(SelfcheckFormat("%s, channel %zu", shipped.baseName, c));
        CHECK((difference) <= (1e-6));
      }
    }
  }
}

TEST_CASE("IABShippedConfigurationTests: "
          "NegativeControlTheOutputCheckRejectsAWrongExpectation") {
  // An object at the front-left corner of the first file (L and R only) sounds
  // in L at kLevel. The expectation of that meets the output; an expectation
  // of the other speaker, of half the level, or of silence does not.
  std::string const text = LoadConfigText(kShipped[0].baseName);
  FileSpeakers const speakers = ParseSpeakers(text);
  std::size_t const left = IndexOf(speakers, "L");
  std::size_t const right = IndexOf(speakers, "R");
  Rendered const output = Render(Kind::SingleThread, text, {0.0f, 0.0f, 0.0f},
                                 kIABSampleRate_48000Hz, kFrameSamples48);
  REQUIRE((output.buffers.size()) == (kShipped[0].channels));
  CHECK(OutputMeetsExpectation(output, kFrameSamples48, {{left, 1.0}}));
  CHECK_FALSE(OutputMeetsExpectation(output, kFrameSamples48, {{right, 1.0}}));
  CHECK_FALSE(OutputMeetsExpectation(output, kFrameSamples48, {{left, 0.5}}));
  CHECK_FALSE(OutputMeetsExpectation(output, kFrameSamples48, {}));
}
