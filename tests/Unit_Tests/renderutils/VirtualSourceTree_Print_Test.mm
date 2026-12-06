// Unit tests for the diagnostic output of VirtualSourceTree (print and
// operator<<): a built tree prints, the stream operator and print give the same
// text, and the depth changes the text. The gains are not checked here.

#include "renderutils/VirtualSources.h"

#import <XCTest/XCTest.h>
#include <sstream>
#include <string>
#include <vector>

using namespace RenderUtils;

@interface VirtualSourceTreePrint_Test : XCTestCase
@end

@implementation VirtualSourceTreePrint_Test

- (void)test_ABuiltTreePrintsAndTheStreamOperatorGivesTheSameText {
  int const gainCount = 4;
  std::vector<VirtualSource> sources(3);
  for (int j = 0; j < 3; j++) {
    sources[static_cast<size_t>(j)].fThetaIndex = j;
    sources[static_cast<size_t>(j)].fTheta = 0.5f * static_cast<float>(j);
    sources[static_cast<size_t>(j)].fSpeakerGains.assign(
        gainCount, 0.25f * static_cast<float>(j + 1));
    sources[static_cast<size_t>(j)].fCount = 1;
  }
  VirtualSourceTree tree(gainCount);
  tree.build(sources.begin(), sources.end());

  std::ostringstream printed, streamed;
  tree.print(printed, 0);
  streamed << tree;
  std::string const text = printed.str();
  XCTAssertFalse(text.empty(), @"a built tree prints something");
  XCTAssertTrue(text == streamed.str(), @"operator<< writes what print writes");
}

- (void)test_TheDepthChangesTheText {
  int const gainCount = 2;
  std::vector<VirtualSource> sources(2);
  for (int j = 0; j < 2; j++) {
    sources[static_cast<size_t>(j)].fThetaIndex = j;
    sources[static_cast<size_t>(j)].fTheta = 1.0f * static_cast<float>(j);
    sources[static_cast<size_t>(j)].fSpeakerGains.assign(gainCount, 0.5f);
    sources[static_cast<size_t>(j)].fCount = 1;
  }
  VirtualSourceTree tree(gainCount);
  tree.build(sources.begin(), sources.end());

  std::ostringstream flat, indented;
  tree.print(flat, 0);
  tree.print(indented, 2);
  XCTAssertFalse(indented.str().empty());
  XCTAssertFalse(flat.str() == indented.str(), @"the depth indents the lines");
}

@end
