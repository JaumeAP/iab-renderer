// Unit tests for the accessors of RendererConfigurationFile that
// RendererConfiguration_Test does not call: the version, the smoothing flag,
// the target soundfield, the speaker and output lookups by name, channel and
// URI, and the errors of the lookups for a speaker that is not there. The
// configuration is the 9.1 OH soundfield of testConfig.h.

#include "renderutils/IRendererConfiguration.h"
#include "renderutils/RendererConfigErrors.h"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "selfcheck_format.h"
#include <cstdint>
#include <string>

#include "testConfig.h"

using namespace RenderUtils;

// The configuration of every test, read before it and freed after it.
namespace {
struct RendererConfigurationAccessors_Test {
  RendererConfigurationAccessors_Test()
      : config_(IRendererConfigurationFile::FromBuffer(
            (char *)IABConfigWith91OHSoundfield.c_str())) {}
  ~RendererConfigurationAccessors_Test() { delete config_; }
  RendererConfigurationAccessors_Test(
      RendererConfigurationAccessors_Test const &) = delete;
  RendererConfigurationAccessors_Test &
  operator=(RendererConfigurationAccessors_Test const &) = delete;

  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  IRendererConfigurationFile *config_;
};
} // namespace

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "TheVersionAndTheSmoothingFlagAreRead") {
  CHECK((config_) != (nullptr));
  if (!config_) {
    return;
  }
  int32_t version = -1;
  CHECK((config_->GetConfigVersion(version)) ==
        (kNoRendererConfigurationError));
  CHECK((version) == (3));
  bool smooth = false;
  CHECK((config_->GetSmooth(smooth)) == (kNoRendererConfigurationError));
  do {
    INFO(SelfcheckFormat("the file says c smooth 1"));
    CHECK((smooth));
  } while (false);
}

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "TheTargetSoundfieldIsTheOneOfTheFile") {
  if (!config_) {
    return;
  }
  std::string soundfield;
  CHECK((config_->GetTargetSoundfield(soundfield)) ==
        (kNoRendererConfigurationError));
  CHECK((soundfield == "http://dts.com/mda/soundfield#91OH"));
}

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "ASpeakerIsFoundByNameAndNotByAnotherName") {
  if (!config_) {
    return;
  }
  bool has = false;
  CHECK((config_->HasSpeaker("L", has)) == (kNoRendererConfigurationError));
  CHECK((has));
  CHECK((config_->HasSpeaker("NOT_A_SPEAKER", has)) ==
        (kNoRendererConfigurationError));
  CHECK_FALSE((has));
}

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "TheChannelAndTheURILookUpTheSameSpeakerAsTheName") {
  if (!config_) {
    return;
  }
  int32_t byName = -1, byChannel = -1, byURI = -1;
  CHECK((config_->GetSpeakerIndexByName("L", byName)) ==
        (kNoRendererConfigurationError));
  CHECK((config_->GetSpeakerIndexbyChannel(0, byChannel)) ==
        (kNoRendererConfigurationError));
  CHECK((config_->GetSpeakerIndexbyURI(
            "urn:smpte:ul:060E2B34.0401010D.03020101.00000000", byURI)) ==
        (kNoRendererConfigurationError));
  CHECK((byChannel) == (byName));
  CHECK((byURI) == (byName));
}

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "TheRendererOutputIndexLookupsAgreeWithTheName") {
  if (!config_) {
    return;
  }
  int32_t byName = -1, byChannel = -1, byURI = -1;
  CHECK((config_->GetRendererOutputIndexByName("L", byName)) ==
        (kNoRendererConfigurationError));
  CHECK((config_->GetRendererOutputIndexbyChannel(0, byChannel)) ==
        (kNoRendererConfigurationError));
  CHECK((config_->GetRendererOutputIndexbyURI(
            "urn:smpte:ul:060E2B34.0401010D.03020101.00000000", byURI)) ==
        (kNoRendererConfigurationError));
  CHECK((byChannel) == (byName));
  CHECK((byURI) == (byName));
}

TEST_CASE_METHOD(RendererConfigurationAccessors_Test,
                 "RendererConfigurationAccessors_Test: "
                 "ALookupOfASpeakerThatIsNotThereFails") {
  if (!config_) {
    return;
  }
  int32_t index = -1;
  CHECK((config_->GetSpeakerIndexbyChannel(999, index)) !=
        (kNoRendererConfigurationError));
  CHECK((config_->GetSpeakerIndexbyURI("urn:not:a:speaker", index)) !=
        (kNoRendererConfigurationError));
  CHECK((config_->GetRendererOutputIndexbyChannel(999, index)) !=
        (kNoRendererConfigurationError));
}
