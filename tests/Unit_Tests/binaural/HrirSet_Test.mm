// Unit tests for the .hrir text reader (ParseHrirSet, ReadHrirSet): a valid set is read with its loudspeakers and taps,
// Find gives a loudspeaker's HRIR, and malformed text or a missing file is refused with an error.

#include "hrir_set.h"

#import <XCTest/XCTest.h>
#include <string>

using namespace CineIA::Binaural;

@interface HrirSet_Test : XCTestCase
@end

@implementation HrirSet_Test

- (void)test_AValidSetIsReadWithItsLoudspeakersAndTaps {
    std::string const text = "hrir 1 48000 2 1\n"
                             "L 0.0001 0.0002\n"
                             "0.5 0.25\n"
                             "0.1 0.2\n";
    HrirSet set;
    std::string error;
    XCTAssertTrue(HrirReader::Parse(text, set, error), @"%s", error.c_str());
    XCTAssertEqual(set.sampleRate, 48000u);
    XCTAssertEqual(set.taps, 2u);
    XCTAssertEqual(set.hrirs.size(), 1u);
}

- (void)test_FindGivesTheLoudspeakerAndNullForAnother {
    std::string const text = "hrir 1 48000 2 1\n"
                             "L 0.0 0.0\n"
                             "0.5 0.25\n"
                             "0.1 0.2\n";
    HrirSet set;
    std::string error;
    XCTAssertTrue(HrirReader::Parse(text, set, error));
    Hrir const *left = set.Find("L");
    XCTAssertNotEqual(left, nullptr);
    if (left) {
        XCTAssertEqual(left->left.size(), 2u);
        XCTAssertEqual(left->right.size(), 2u);
        XCTAssertEqual(left->left[0], 0.5f);
        XCTAssertEqual(left->right[1], 0.2f);
    }
    XCTAssertEqual(set.Find("R"), nullptr);
}

- (void)test_MalformedTextIsRefusedWithAnError {
    HrirSet set;
    std::string error;
    XCTAssertFalse(HrirReader::Parse("", set, error));
    XCTAssertFalse(error.empty(), @"an empty file is refused");

    error.clear();
    XCTAssertFalse(HrirReader::Parse("wav 1 48000 2 1\n", set, error));
    XCTAssertFalse(error.empty(), @"a wrong header is refused");

    error.clear();
    XCTAssertFalse(HrirReader::Parse("hrir 1 48000 0 1\n", set, error));
    XCTAssertFalse(error.empty(), @"zero taps are refused");
}

- (void)test_AFileThatEndsEarlyIsRefused {
    HrirSet set;
    std::string error;
    XCTAssertFalse(HrirReader::Parse("hrir 1 48000 2 1\nL 0.0 0.0\n0.5 0.25\n", set, error));
    XCTAssertFalse(error.empty(), @"the second tap line is missing");
}

- (void)test_ALoudspeakerLineWithoutItsDelaysIsRefused {
    HrirSet set;
    std::string error;
    XCTAssertFalse(HrirReader::Parse("hrir 1 48000 2 1\nL 0.0\n0.5 0.25\n0.1 0.2\n", set, error));
    XCTAssertFalse(error.empty());
}

- (void)test_AMissingFileIsRefused {
    HrirSet set;
    std::string error;
    XCTAssertFalse(HrirReader::Read("/nonexistent/path/set.hrir", set, error));
    XCTAssertFalse(error.empty(), @"cannot open the file");
}

@end
