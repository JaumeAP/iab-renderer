// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the two-name patch line of a renderer configuration ("p L C": a 2D pair of horizon speakers, used by
// the horizontal layouts such as 5.0 and 7.0): the configuration loads, and a pair that names an unknown speaker or a
// speaker off the horizon is refused.

#include <catch2/catch_test_macros.hpp>
#include "renderutils/IRendererConfiguration.h"
#include <memory>
#include <string>

using namespace RenderUtils;

namespace {
// A horizontal 5.0 layout, its patches the five 2D pairs, with an extra line appended by the test.
std::string Config(std::string const &iExtraSpeakers, std::string const &iPatches) {
  return std::string("v\t3\nk\tauthtool\tmanually-created\nk\tauthtoolversion\t1.0\nc\tsmooth\t1\n"
                     "e\ttag:dts.com,2015:dtsx:channel-layout:5.0\n"
                     "s\tL\t0\t-30\t0\turn:smpte:ul:060E2B34.0401010D.03020101\n"
                     "s\tC\t1\t0\t0\turn:smpte:ul:060E2B34.0401010D.03020103\n"
                     "s\tR\t2\t30\t0\turn:smpte:ul:060E2B34.0401010D.03020102\n"
                     "s\tLS\t3\t-110\t0\turn:smpte:ul:060E2B34.0401010D.03020105\n"
                     "s\tRS\t4\t110\t0\turn:smpte:ul:060E2B34.0401010D.03020106\n") +
         iExtraSpeakers + iPatches;
}
const char *kFivePairs = "p\tL\tC\np\tC\tR\np\tR\tRS\np\tRS\tLS\np\tLS\tL\n";

bool Loads(std::string const &iText) {
  std::string copy = iText;
  std::unique_ptr<IRendererConfigurationFile> config(IRendererConfigurationFile::FromBuffer(copy.data()));
  return config != nullptr;
}
} // namespace

TEST_CASE("A configuration made of 2D pairs of horizon speakers loads", "[configpair]") {
  CHECK(Loads(Config("", kFivePairs)));
}

TEST_CASE("A 2D pair that names an unknown speaker is refused", "[configpair]") {
  CHECK_FALSE(Loads(Config("", "p\tL\tC\np\tC\tNOSUCH\n")));
}

TEST_CASE("A 2D pair with a speaker off the horizon is refused", "[configpair]") {
  // A height speaker (elevation 45) cannot be in a pair.
  CHECK_FALSE(Loads(Config("s\tTFL\t5\t-30\t45\turn:smpte:ul:060E2B34.0401010D.0302010B\n", "p\tL\tTFL\n")));
}
