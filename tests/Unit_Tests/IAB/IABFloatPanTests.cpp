// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for IABObjectSubBlockRenderer::PanOf on an IABFloatPan: the float values come out quantised as an IAB
// frame's values are (the same IABGain, CartesianPosInUnitCube, IABObjectSpread, snap and zone gain types), the snap
// tolerance is clamped to 0..1 and maps to 0..4095, and the zone gains are read only when zone control is on.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABRendererAPI.h"
#include "common/IABElements.h"
#include "renderer/IABRendererMT.h"

using namespace SMPTE::ImmersiveAudioBitstream;

TEST_CASE("PanOf on a float pan quantises as the IAB value types do", "[floatpan]") {
  IABFloatPan pan;
  pan.x = 0.25f, pan.y = 0.75f, pan.z = 0.5f;
  pan.gain = 0.5f;
  SubBlockPan out;
  IABObjectSubBlockRenderer::PanOf(pan, out);

  // The expected values come from the value types themselves, set from the same floats.
  IABGain expectedGain;
  expectedGain.setIABGain(0.5f);
  CartesianPosInUnitCube expectedPosition;
  expectedPosition.setIABObjectPosition(0.25f, 0.75f, 0.5f);

  CHECK(out.panInfoExists == 1);
  CHECK(out.gain.getIABGain() == expectedGain.getIABGain());
  float x = 0.0f, y = 0.0f, z = 0.0f, ex = 0.0f, ey = 0.0f, ez = 0.0f;
  out.position.getIABObjectPosition(x, y, z);
  expectedPosition.getIABObjectPosition(ex, ey, ez);
  CHECK(x == ex);
  CHECK(y == ey);
  CHECK(z == ez);
  // And the quantisation is a small step, so the value stays near what was given.
  CHECK(out.gain.getIABGain() == Catch::Approx(0.5f).margin(0.001));
  CHECK(x == Catch::Approx(0.25f).margin(0.0001));
}

TEST_CASE("PanOf clamps the snap tolerance to 0..1 and maps it to 0..4095", "[floatpan]") {
  IABFloatPan pan;
  pan.snap = true;
  SubBlockPan out;

  pan.snapTolerance = 1.0f;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.snap.objectSnapPresent_ == 1);
  CHECK(out.snap.objectSnapTolerance_ == 4095);

  pan.snapTolerance = 7.0f;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.snap.objectSnapTolerance_ == 4095);

  pan.snapTolerance = -3.0f;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.snap.objectSnapTolerance_ == 0);

  pan.snapTolerance = 0.5f;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.snap.objectSnapTolerance_ == 2048); // lround(0.5 * 4095) = 2048

  pan.snap = false;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.snap.objectSnapPresent_ == 0);
}

TEST_CASE("PanOf reads the zone gains only when zone control is on", "[floatpan]") {
  IABFloatPan pan;
  for (int i = 0; i < 9; i++) {
    pan.zoneGains[i] = 0.0f;
  }
  SubBlockPan out;

  pan.zoneControl = false;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.zones.objectZoneControl_ == 0);
  IABObjectZoneGain9 defaults;
  for (int i = 0; i < 9; i++) {
    CHECK(out.zones.zoneGains_[i].getIABZoneGain() == defaults.zoneGains_[i].getIABZoneGain());
  }

  pan.zoneControl = true;
  IABObjectSubBlockRenderer::PanOf(pan, out);
  CHECK(out.zones.objectZoneControl_ == 1);
  for (int i = 0; i < 9; i++) {
    CHECK(out.zones.zoneGains_[i].getIABZoneGain() == 0.0f);
  }
}
