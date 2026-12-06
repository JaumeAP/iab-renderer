// Unit tests for the accessors of RendererConfigurationFile that
// RendererConfiguration_Test does not call: the version, the smoothing flag,
// the target soundfield, the speaker and output lookups by name, channel and
// URI, and the errors of the lookups for a speaker that is not there. The
// configuration is the 9.1 OH soundfield of testConfig.h.

#include "renderutils/RendererConfigurationFile.h"
#include "renderutils/RendererConfigErrors.h"

#import <XCTest/XCTest.h>
#include <cstdint>
#include <string>

#include "testConfig.h"

using namespace RenderUtils;

@interface RendererConfigurationAccessors_Test : XCTestCase
@end

@implementation RendererConfigurationAccessors_Test {
  IRendererConfigurationFile *config_;
}

- (void)setUp {
  config_ = IRendererConfigurationFile::FromBuffer(
      (char *)IABConfigWith91OHSoundfield.c_str());
}

- (void)tearDown {
  delete config_;
  config_ = nullptr;
}

- (void)test_TheVersionAndTheSmoothingFlagAreRead {
  XCTAssertNotEqual(config_, nullptr);
  if (!config_) {
    return;
  }
  int32_t version = -1;
  XCTAssertEqual(config_->GetConfigVersion(version),
                 kNoRendererConfigurationError);
  XCTAssertEqual(version, 3);
  bool smooth = false;
  XCTAssertEqual(config_->GetSmooth(smooth), kNoRendererConfigurationError);
  XCTAssertTrue(smooth, @"the file says c smooth 1");
}

- (void)test_TheTargetSoundfieldIsTheOneOfTheFile {
  if (!config_) {
    return;
  }
  std::string soundfield;
  XCTAssertEqual(config_->GetTargetSoundfield(soundfield),
                 kNoRendererConfigurationError);
  XCTAssertTrue(soundfield == "http://dts.com/mda/soundfield#91OH");
}

- (void)test_ASpeakerIsFoundByNameAndNotByAnotherName {
  if (!config_) {
    return;
  }
  bool has = false;
  XCTAssertEqual(config_->HasSpeaker("L", has), kNoRendererConfigurationError);
  XCTAssertTrue(has);
  XCTAssertEqual(config_->HasSpeaker("NOT_A_SPEAKER", has),
                 kNoRendererConfigurationError);
  XCTAssertFalse(has);
}

- (void)test_TheChannelAndTheURILookUpTheSameSpeakerAsTheName {
  if (!config_) {
    return;
  }
  int32_t byName = -1, byChannel = -1, byURI = -1;
  XCTAssertEqual(config_->GetSpeakerIndexByName("L", byName),
                 kNoRendererConfigurationError);
  XCTAssertEqual(config_->GetSpeakerIndexbyChannel(0, byChannel),
                 kNoRendererConfigurationError);
  XCTAssertEqual(config_->GetSpeakerIndexbyURI(
                     "urn:smpte:ul:060E2B34.0401010D.03020101.00000000", byURI),
                 kNoRendererConfigurationError);
  XCTAssertEqual(byChannel, byName);
  XCTAssertEqual(byURI, byName);
}

- (void)test_TheRendererOutputIndexLookupsAgreeWithTheName {
  if (!config_) {
    return;
  }
  int32_t byName = -1, byChannel = -1, byURI = -1;
  XCTAssertEqual(config_->GetRendererOutputIndexByName("L", byName),
                 kNoRendererConfigurationError);
  XCTAssertEqual(config_->GetRendererOutputIndexbyChannel(0, byChannel),
                 kNoRendererConfigurationError);
  XCTAssertEqual(config_->GetRendererOutputIndexbyURI(
                     "urn:smpte:ul:060E2B34.0401010D.03020101.00000000", byURI),
                 kNoRendererConfigurationError);
  XCTAssertEqual(byChannel, byName);
  XCTAssertEqual(byURI, byName);
}

- (void)test_ALookupOfASpeakerThatIsNotThereFails {
  if (!config_) {
    return;
  }
  int32_t index = -1;
  XCTAssertNotEqual(config_->GetSpeakerIndexbyChannel(999, index),
                    kNoRendererConfigurationError);
  XCTAssertNotEqual(config_->GetSpeakerIndexbyURI("urn:not:a:speaker", index),
                    kNoRendererConfigurationError);
  XCTAssertNotEqual(config_->GetRendererOutputIndexbyChannel(999, index),
                    kNoRendererConfigurationError);
}

@end
