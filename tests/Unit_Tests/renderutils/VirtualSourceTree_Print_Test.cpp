// Unit tests for the diagnostic output of VirtualSourceTree (print and
// operator<<): a built tree prints, the stream operator and print give the same
// text, and the depth changes the text. The gains are not checked here.

#include "renderutils/VirtualSources.h"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "selfcheck_format.h"
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

using namespace RenderUtils;

TEST_CASE("VirtualSourceTreePrint_Test: "
          "ABuiltTreePrintsAndTheStreamOperatorGivesTheSameText") {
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
  do {
    INFO(SelfcheckFormat("a built tree prints something"));
    CHECK_FALSE((text.empty()));
  } while (false);
  do {
    INFO(SelfcheckFormat("operator<< writes what print writes"));
    CHECK((text == streamed.str()));
  } while (false);
}

TEST_CASE("VirtualSourceTreePrint_Test: TheDepthChangesTheText") {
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
  CHECK_FALSE((indented.str().empty()));
  do {
    INFO(SelfcheckFormat("the depth indents the lines"));
    CHECK_FALSE((flat.str() == indented.str()));
  } while (false);
}
