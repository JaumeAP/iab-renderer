// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the state machine of CommonStream::CRC16Generator: which
// states count as "the CRC is in use" (useCRC).

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "commonstream/hash/CRC16.h"
#include "commonstream/hash/CRCGenerator.h"
#include "selfcheck_format.h"

using namespace CommonStream;

TEST_CASE("CRC16StateTests: UseCRCFollowsTheStartPauseResumeStopCycle") {
  CRC16Generator crc;

  do {
    INFO(SelfcheckFormat("a new generator is stopped and not in use"));
    CHECK((crc.getState()) == (CRCGenerator::eCRCState_Stopped));
    CHECK_FALSE((crc.useCRC()));
  } while (false);

  REQUIRE((crc.start()));
  do {
    INFO(SelfcheckFormat("a started generator is in use"));
    CHECK((crc.useCRC()));
  } while (false);

  REQUIRE((crc.pause()));
  do {
    INFO(SelfcheckFormat("a paused generator is still in use"));
    CHECK((crc.getState()) == (CRCGenerator::eCRCState_Paused));
    CHECK((crc.useCRC()));
  } while (false);

  REQUIRE((crc.resume()));
  CHECK((crc.useCRC()));

  REQUIRE((crc.stop()));
  do {
    INFO(SelfcheckFormat("a stopped generator is not in use"));
    CHECK((crc.getState()) == (CRCGenerator::eCRCState_Stopped));
    CHECK_FALSE((crc.useCRC()));
  } while (false);
}
