/**
 * IABSubBlockPan.cpp
 *
 * @file
 */

#include "renderer/IABSubBlockPan.h"

namespace SMPTE {
namespace ImmersiveAudioBitstream {
void IABObjectSubBlockRenderer::PanOf(
    const IABObjectSubBlockInterface &iIABObjectSubBlock, SubBlockPan &oPan) {
  iIABObjectSubBlock.GetPanInfoExists(oPan.panInfoExists);
  iIABObjectSubBlock.GetObjectGain(oPan.gain);
  iIABObjectSubBlock.GetObjectPositionToUnitCube(oPan.position);
  iIABObjectSubBlock.GetObjectSpread(oPan.spread);
  iIABObjectSubBlock.GetObjectSnap(oPan.snap);
  iIABObjectSubBlock.GetObjectZoneGains9(oPan.zones);
}

void IABObjectSubBlockRenderer::PanOf(const IABFloatPan &iPan,
                                      SubBlockPan &oPan) {
  // Through the IAB value types, so that the values are quantised as an IAB
  // frame's are.
  oPan.panInfoExists = 1;
  oPan.gain.setIABGain(iPan.gain);
  oPan.position.setIABObjectPosition(iPan.x, iPan.y, iPan.z);
  oPan.spread.setIABObjectSpread(iPan.spreadMode, iPan.spreadX, iPan.spreadY,
                                 iPan.spreadZ);
  oPan.snap = IABObjectSnap();
  oPan.snap.objectSnapPresent_ = iPan.snap ? 1 : 0;
  float const tolerance =
      iPan.snapTolerance < 0.0f
          ? 0.0f
          : (iPan.snapTolerance > 1.0f ? 1.0f : iPan.snapTolerance);
  oPan.snap.objectSnapTolerance_ =
      static_cast<uint16_t>(tolerance * 4095.0f + 0.5f);
  oPan.zones = IABObjectZoneGain9();
  oPan.zones.objectZoneControl_ = iPan.zoneControl ? 1 : 0;
  for (int z = 0; z < 9 && iPan.zoneControl; z++) {
    oPan.zones.zoneGains_[z].setIABZoneGain(iPan.zoneGains[z]);
  }
}

} // namespace ImmersiveAudioBitstream
} // namespace SMPTE
