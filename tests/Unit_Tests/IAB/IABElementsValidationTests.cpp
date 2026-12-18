// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the validation of the IAB elements (Validate() of IABFrame,
// bed, object, DLC, ...). Each scenario is an element that breaks several
// constraints. Two checks run on it:
//  - a handler that always continues receives exactly the expected issues, in
//    order;
//  - a handler that stops at the n-th issue receives the first n issues and no
//    other, and Validate returns false, for every n. A validator that goes on
//    after a stop request, or stops when it was told to continue, fails one of
//    the runs.
// The expected issue lists are characterization values taken from this
// implementation: the order is the order of the checks in the code.

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "IABValidatorAPI.h"
#include "common/IABElements.h"
#include "selfcheck_format.h"
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <functional>
#include <utility>
#include <string>
#include <vector>

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

// What a scenario expects of each issue: the error code and the constraint set.
using Issue = std::pair<int32_t, int32_t>;

// Records the issues, and answers false at the issue numbered iStopAt (1-based;
// 0 never stops).
class RecordingHandler : public IABEventHandler {
public:
  explicit RecordingHandler(std::size_t iStopAt) : stopAt_(iStopAt) {}
  bool Handle(const ValidationIssue &iIssue) override {
    issues_.push_back(Issue(static_cast<int32_t>(iIssue.errorCode_),
                            static_cast<int32_t>(iIssue.isBeingValidated_)));
    return issues_.size() != stopAt_;
  }
  std::vector<Issue> const &Issues() const { return issues_; }

private:
  std::size_t stopAt_;
  std::vector<Issue> issues_;
};

std::string Describe(std::vector<Issue> const &iIssues) {
  std::string text;
  for (Issue const &issue : iIssues) {
    text += "{" + std::to_string(issue.first) + "," +
            std::to_string(issue.second) + "},";
  }
  return text;
}

// Runs the two checks on one element. iCheckedValidate calls the element's
// Validate.
void CheckScenario(
    std::function<bool(IABEventHandler &, ValidationIssue &)> const
        &iCheckedValidate,
    std::vector<Issue> const &iExpected) {
  {
    RecordingHandler handler(0);
    ValidationIssue issue;
    bool const result = iCheckedValidate(handler, issue);
    INFO(
        SelfcheckFormat("issues seen: %s", Describe(handler.Issues()).c_str()));
    CHECK((handler.Issues()) == (iExpected));
    CHECK((result));
  }
  for (std::size_t stopAt = 1; stopAt <= iExpected.size(); stopAt++) {
    RecordingHandler handler(stopAt);
    ValidationIssue issue;
    bool const result = iCheckedValidate(handler, issue);
    INFO(SelfcheckFormat("stop at issue %zu", stopAt));
    CHECK_FALSE((result));
    CHECK((handler.Issues().size()) == (stopAt));
    CHECK((std::vector<Issue>(iExpected.begin(),
                              iExpected.begin() +
                                  static_cast<std::ptrdiff_t>(stopAt))) ==
          (handler.Issues()));
  }
}

} // namespace

TEST_CASE("IABElementsValidationTests: AFrameThatBreaksTheHeaderLimits") {
  IABFrame frame;
  frame.SetVersion(9);
  frame.SetFrameRate(static_cast<IABFrameRateType>(10));
  frame.SetMaxRendered(static_cast<IABMaxRenderedRangeType>(2000));
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return frame.Validate(h, i); },
                {{10001, 0},
                 {10004, 0},
                 {10005, 0},
                 {11005, 0},
                 {10001, 3},
                 {10004, 3},
                 {10005, 3},
                 {11005, 3}});
}

TEST_CASE("IABElementsValidationTests: APcmElementWithAudioDataIdZero") {
  IABAudioDataPCM pcm(kIABFrameRate_24FPS, kIABSampleRate_48000Hz,
                      kIABBitDepth_24Bit);
  pcm.SetAudioDataID(0);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return pcm.Validate(h, i); },
                {{10058, 0}, {10060, 1}, {10058, 3}});
}

TEST_CASE("IABElementsValidationTests: ADlcElementWithAudioDataIdZero") {
  iabError error = 0;
  IABAudioDataDLC dlc(kIABFrameRate_24FPS, error);
  dlc.SetAudioDataID(0);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return dlc.Validate(h, i); },
                {{10053, 0}, {10053, 3}, {10057, 4}});
}

TEST_CASE("IABElementsValidationTests: ADefaultAuthoringToolInfo") {
  IABAuthoringToolInfo info;
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return info.Validate(h, i); },
                {{10123, 2}});
}

TEST_CASE("IABElementsValidationTests: ADefaultUserData") {
  IABUserData data;
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return data.Validate(h, i); },
                {{10062, 1}});
}

TEST_CASE("IABElementsValidationTests: AChannelWithAnInvalidIdAndDecorInfo") {
  IABChannel channel;
  channel.SetChannelID(static_cast<IABChannelIDType>(31));
  channel.SetDecorInfoExists(1);
  IABDecorCoeff decor = IABDecorCoeff();
  decor.decorCoefPrefix_ = static_cast<IABDecorCoeffPrefixType>(3);
  channel.SetDecorCoef(decor);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return channel.Validate(h, i); },
                {{11008, 0},
                 {10019, 0},
                 {10102, 2},
                 {10106, 2},
                 {11008, 3},
                 {10019, 3},
                 {10125, 5},
                 {10127, 5}});
}

TEST_CASE(
    "IABElementsValidationTests: ARemapSubBlockWithABadRowAndDestination") {
  IABBedRemapSubBlock subBlock(1, 2);
  subBlock.SetRemapInfoExists(1);
  std::vector<IABRemapCoeff *> rows;
  subBlock.GetRemapCoeffArray(rows);
  rows[0]->setDestinationChannelID(static_cast<IABChannelIDType>(31));
  rows[0]->setRemapCoeffVector(std::vector<IABGain>(3));
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return subBlock.Validate(h, i); },
                {{10033, 0}, {11013, 0}, {10033, 3}, {11013, 3}});
}

TEST_CASE("IABElementsValidationTests: ARemapWithAnInvalidUseCase") {
  IABBedRemap remap(1, 2, kIABFrameRate_24FPS);
  remap.SetRemapUseCase(static_cast<IABUseCaseType>(0x40));
  std::vector<IABBedRemapSubBlock *> blocks;
  remap.GetRemapSubBlocks(blocks);
  blocks[0]->SetRemapInfoExists(1);
  std::vector<IABRemapCoeff *> rows;
  blocks[0]->GetRemapCoeffArray(rows);
  rows[0]->setDestinationChannelID(static_cast<IABChannelIDType>(31));
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return remap.Validate(h, i); },
                {{11012, 0},
                 {11013, 0},
                 {11013, 3},
                 {10036, 1},
                 {11012, 3},
                 {11013, 0},
                 {11013, 3}});
}

TEST_CASE("IABElementsValidationTests: ABedWithBadMetadataAndSubElements") {
  IABBedDefinition bed(kIABFrameRate_24FPS);
  bed.SetConditionalBed(1);
  bed.SetBedUseCase(static_cast<IABUseCaseType>(0x40));
  IABAudioDescription description;
  description.audioDescription_ = static_cast<IABAudioDescriptionType>(0xC0);
  description.audioDescriptionText_ = std::string(70, 'x');
  bed.SetAudioDescription(description);
  // The bed owns the sub-elements.
  std::vector<IABElement *> subElements;
  subElements.push_back(new IABBedRemap(1, 2, kIABFrameRate_24FPS));
  subElements.push_back(new IABBedDefinition(kIABFrameRate_24FPS));
  REQUIRE(bed.SetSubElements(subElements) == kIABNoError);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return bed.Validate(h, i); },
                {{11007, 0},
                 {11009, 0},
                 {10020, 0},
                 {10031, 0},
                 {10031, 3},
                 {10112, 2},
                 {10037, 4},
                 {10101, 2},
                 {10024, 4},
                 {10101, 2},
                 {10024, 4},
                 {10023, 1},
                 {10103, 2},
                 {11007, 3},
                 {11009, 3},
                 {10020, 3},
                 {10023, 4}});
}

TEST_CASE("IABElementsValidationTests: AnObjectSubBlockWithInStreamZoneGains") {
  IABObjectSubBlock subBlock;
  subBlock.SetPanInfoExists(1);
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
  zones.objectZoneControl_ = 1;
  for (IABObjectZoneGain &zone : zones.zoneGains_) {
    zone.setIABZoneGain(0.5f);
  }
  subBlock.SetObjectZoneGains9(zones);
  IABDecorCoeff decor = IABDecorCoeff();
  decor.decorCoefPrefix_ = static_cast<IABDecorCoeffPrefixType>(2);
  subBlock.SetDecorCoef(decor);
  IABObjectSnap snap = IABObjectSnap();
  snap.objectSnapPresent_ = 1;
  snap.objectSnapTolExists_ = 1;
  subBlock.SetObjectSnap(snap);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return subBlock.Validate(h, i); },
                {{10116, 2}, {10116, 2}, {10116, 2}, {10116, 2}, {10116, 2},
                 {10116, 2}, {10116, 2}, {10116, 2}, {10116, 2}, {10117, 2},
                 {10118, 2}, {10119, 2}, {10129, 5}, {10129, 5}, {10129, 5},
                 {10129, 5}, {10129, 5}, {10129, 5}, {10129, 5}, {10129, 5},
                 {10129, 5}, {10130, 5}, {10131, 5}, {10132, 5}});
}

TEST_CASE("IABElementsValidationTests: AnObjectSubBlockWithANonPresetZoneSet") {
  IABObjectSubBlock subBlock;
  subBlock.SetPanInfoExists(1);
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
  zones.objectZoneControl_ = 1;
  for (IABObjectZoneGain &zone : zones.zoneGains_) {
    zone.setIABZoneGain(1.0f);
  }
  zones.zoneGains_[3].setIABZoneGain(0.0f);
  zones.zoneGains_[5].setIABZoneGain(0.0f);
  subBlock.SetObjectZoneGains9(zones);
  IABDecorCoeff decor = IABDecorCoeff();
  decor.decorCoefPrefix_ = static_cast<IABDecorCoeffPrefixType>(3);
  subBlock.SetDecorCoef(decor);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return subBlock.Validate(h, i); },
                {{10045, 0},
                 {10124, 2},
                 {10117, 2},
                 {10118, 2},
                 {10045, 3},
                 {11100, 5},
                 {10130, 5},
                 {10131, 5}});
}

TEST_CASE("IABElementsValidationTests: AnObjectWithBadMetadataAndSubElements") {
  IABObjectDefinition object(kIABFrameRate_24FPS);
  object.SetConditionalObject(1);
  object.SetObjectUseCase(static_cast<IABUseCaseType>(0x40));
  IABAudioDescription description;
  description.audioDescription_ = static_cast<IABAudioDescriptionType>(0xC0);
  description.audioDescriptionText_ = std::string(70, 'x');
  object.SetAudioDescription(description);
  // The object owns the sub-elements.
  std::vector<IABElement *> subElements;
  subElements.push_back(new IABObjectZoneDefinition19(kIABFrameRate_24FPS));
  subElements.push_back(new IABObjectDefinition(kIABFrameRate_24FPS));
  REQUIRE(object.SetSubElements(subElements) == kIABNoError);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return object.Validate(h, i); },
                {{11014, 0},
                 {10041, 0},
                 {11015, 0},
                 {10046, 0},
                 {10051, 0},
                 {10051, 3},
                 {10122, 2},
                 {10113, 2},
                 {10041, 0},
                 {10041, 3},
                 {10113, 2},
                 {10049, 4},
                 {10048, 1},
                 {10114, 2},
                 {11014, 3},
                 {10041, 3},
                 {11015, 3},
                 {10046, 3},
                 {10048, 4}});
}

// IABFrame keeps its element size protected; the size is only known after
// packing, so a test sets it directly.
namespace {
// The frame already inherits several bases; this adds none of its own.
// NOLINTNEXTLINE(misc-multiple-inheritance)
struct SizedFrame : IABFrame {
  SizedFrame() : IABElement(kIABElementID_IAFrame) {}
  void Size(IABElementSizeType iSize) { SetElementSize(iSize); }
};
} // namespace

TEST_CASE("IABElementsValidationTests: AFrameAtAndOverTheST429SizeLimit") {
  // 24 fps limit of ST 429-18 is 781250 bytes.
  SizedFrame atLimit;
  atLimit.Size(781250);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return atLimit.Validate(h, i); },
                {});
  SizedFrame overLimit;
  overLimit.Size(781251);
  overLimit.SetBitDepth(kIABBitDepth_16Bit);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return overLimit.Validate(h, i); },
                {{10012, 1}, {10003, 1}, {10003, 4}});
}

TEST_CASE(
    "IABElementsValidationTests: AFrameAt96kHzWith16BitsAndTooManyObjects") {
  IABFrame frame;
  frame.SetSampleRate(kIABSampleRate_96000Hz);
  frame.SetBitDepth(kIABBitDepth_16Bit);
  frame.SetMaxRendered(static_cast<IABMaxRenderedRangeType>(100));
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return frame.Validate(h, i); },
                {{10005, 0},
                 {11005, 0},
                 {10003, 1},
                 {10100, 2},
                 {10005, 3},
                 {11005, 3},
                 {10003, 4}});
}

TEST_CASE("IABElementsValidationTests: AFrameAt48kHzWithTooManyObjects") {
  IABFrame frame;
  frame.SetMaxRendered(static_cast<IABMaxRenderedRangeType>(200));
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return frame.Validate(h, i); },
                {{10005, 0}, {11005, 0}, {10005, 3}, {11005, 3}});
}

TEST_CASE("IABElementsValidationTests: ARemapSubBlockWithTwoBadDestinations") {
  IABBedRemapSubBlock subBlock(2, 2);
  subBlock.SetRemapInfoExists(1);
  std::vector<IABRemapCoeff *> rows;
  subBlock.GetRemapCoeffArray(rows);
  for (IABRemapCoeff *row : rows) {
    row->setDestinationChannelID(static_cast<IABChannelIDType>(31));
  }
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return subBlock.Validate(h, i); },
                {{11013, 0}, {11013, 0}, {11013, 3}, {11013, 3}});
}

TEST_CASE(
    "IABElementsValidationTests: AFrameStopsAtTheFirstSubElementThatStops") {
  IABFrame frame;
  // The frame owns the sub-elements.
  std::vector<IABElement *> subElements;
  for (int n = 0; n < 2; n++) {
    auto *pcm = new IABAudioDataPCM(kIABFrameRate_24FPS, kIABSampleRate_48000Hz,
                                    kIABBitDepth_24Bit);
    pcm->SetAudioDataID(0);
    subElements.push_back(pcm);
  }
  REQUIRE(frame.SetSubElements(subElements) == kIABNoError);
  CheckScenario(
      [&](IABEventHandler &h, ValidationIssue &i) {
        return frame.Validate(h, i);
      },
      {{10058, 0}, {10060, 1}, {10058, 3}, {10058, 0}, {10060, 1}, {10058, 3}});
}

TEST_CASE(
    "IABElementsValidationTests: AFrameStopsAtTheFirstWarningSubElement") {
  IABFrame frame;
  // The frame owns the sub-elements. SetSubElements() only accepts the float
  // audio element among those the frame answers with a warning only.
  const std::vector<IABElement *> subElements{new IABAudioDataFloat(1),
                                              new IABAudioDataFloat(1)};
  REQUIRE(frame.SetSubElements(subElements) == kIABNoError);
  CheckScenario([&](IABEventHandler &h,
                    ValidationIssue &i) { return frame.Validate(h, i); },
                {{11004, 0}, {11004, 0}});
}
