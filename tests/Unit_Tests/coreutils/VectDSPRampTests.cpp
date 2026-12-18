// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the exact values of the linear ramp of CoreUtils::VectDSP: a
// ramp of N samples starts at the start value and ends exactly at the end
// value.

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include "coreutils/VectDSP.h"
#include "selfcheck_format.h"

using namespace CoreUtils;

TEST_CASE("VectDSPRampTests: ThreeSamplesGoFromStartThroughTheMiddleToEnd") {
  VectDSP dsp;
  float out[3] = {-1.0f, -1.0f, -1.0f};

  dsp.ramp(0.0f, 1.0f, out, 3);

  do {
    INFO(SelfcheckFormat("the ramp starts at the start value"));
    CHECK_THAT(out[0], Catch::Matchers::WithinAbs(0.0, 1e-6));
  } while (false);
  do {
    INFO(SelfcheckFormat("the middle sample is halfway"));
    CHECK_THAT(out[1], Catch::Matchers::WithinAbs(0.5, 1e-6));
  } while (false);
  do {
    INFO(SelfcheckFormat("the last sample is exactly the end value"));
    CHECK_THAT(out[2], Catch::Matchers::WithinAbs(1.0, 1e-6));
  } while (false);
}

TEST_CASE("VectDSPRampTests: ADescendingRampEndsOnTheEndValue") {
  VectDSP dsp;
  float out[5] = {};

  dsp.ramp(2.0f, -2.0f, out, 5);

  CHECK_THAT(out[0], Catch::Matchers::WithinAbs(2.0, 1e-6));
  CHECK_THAT(out[1], Catch::Matchers::WithinAbs(1.0, 1e-6));
  CHECK_THAT(out[2], Catch::Matchers::WithinAbs(0.0, 1e-6));
  CHECK_THAT(out[3], Catch::Matchers::WithinAbs(-1.0, 1e-6));
  CHECK_THAT(out[4], Catch::Matchers::WithinAbs(-2.0, 1e-6));
}
