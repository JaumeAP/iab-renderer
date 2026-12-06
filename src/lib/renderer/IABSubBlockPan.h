/**
 * IABSubBlockPan.h
 *
 * What is left of IABRendererMT.h in this repository: the pan of one object
 * sub-block, read from an IABObjectSubBlock or from an IABFloatPan, as the IAB
 * value types quantise it. StreamRenderer renders from it. The frame renderer
 * (IABRendererMT) was removed on 2026-12-01.
 *
 * @file
 */

#ifndef __IABSUBBLOCKPAN_H__
#define __IABSUBBLOCKPAN_H__

#include "common/IABElements.h"
#include "IABRendererAPI.h"
#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/IABInterior/IABInterior.h"
#include "IABConfigTables.h"
#include "renderer/IABObjectZones/IABObjectZones.h"
#include "renderer/IABDecorrelation/IABDecorrelation.h"

namespace SMPTE {
namespace ImmersiveAudioBitstream {
/**
 * The pan of one object sub-block as the sub-block renderer reads it, from an
 * IABObjectSubBlock or from an IABFloatPan: the same value types, so both
 * render the same.
 */
struct SubBlockPan {
  uint8_t panInfoExists = 1;
  IABGain gain;
  CartesianPosInUnitCube position;
  IABObjectSpread spread;
  IABObjectSnap snap = IABObjectSnap();
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
};

class IABObjectSubBlockRenderer {
public:
  // The pan of a sub-block, read from an IAB sub-block or from a float pan
  // (quantised as the IAB values are).
  static void PanOf(const IABObjectSubBlockInterface &iIABObjectSubBlock,
                    SubBlockPan &oPan);
  static void PanOf(const IABFloatPan &iPan, SubBlockPan &oPan);
};

} // namespace ImmersiveAudioBitstream
} // namespace SMPTE

#endif // __IABSUBBLOCKPAN_H__
