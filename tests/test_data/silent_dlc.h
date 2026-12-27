// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.

// A coded AudioDataDLC element of silence, for the tests that need an element
// with audio in it: the library decodes DLC and does not encode it.

#ifndef SILENT_DLC_H
#define SILENT_DLC_H

#include "IABDataTypes.h"
#include "IABErrors.h"
#include "common/IABElements.h"
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>

// The element as bytes. ST 2098-2 9.6: DLCSampleRate (2 bits), ShiftBits (5),
// no predictor region (2 bits, 0) and, for each sub-block, PCM residuals (1
// bit, 0) of BitDepth 0 (5 bits); at 96 kHz the regions and sub-blocks come
// twice. iAudioDataID must be below 255.
inline std::string
SilentDLCBytes(SMPTE::ImmersiveAudioBitstream::IABFrameRateType iFrameRate,
               SMPTE::ImmersiveAudioBitstream::IABSampleRateType iSampleRate,
               uint32_t iAudioDataID) {
  using namespace SMPTE::ImmersiveAudioBitstream;
  // NumDLCSubBlocks, table 30, in the order of the frame rate codes.
  static const size_t kSubBlocks[] = {10, 10, 8, 5, 5, 4, 5, 4, 4};
  bool const is96 = iSampleRate == kIABSampleRate_96000Hz;
  size_t const layerBits = 2 + 6 * kSubBlocks[static_cast<size_t>(iFrameRate)];
  size_t const bits = 2 + 5 + (is96 ? 2 : 1) * layerBits;
  std::string coded((bits + 7) / 8, '\0');
  coded[0] = is96 ? '\x50' : '\x10'; // the sample rate, and ShiftBits 8

  std::string element("\xFF\x02\x00", 3); // ElementID, plex(8) of 0x200
  element += static_cast<char>(1 + 2 + coded.size()); // ElementSize
  element += static_cast<char>(iAudioDataID);
  element += '\0'; // DLCSize, 16 bits
  element += static_cast<char>(coded.size());
  return element + coded;
}

// Loads that silence into iElement, made for the same rates.
inline SMPTE::ImmersiveAudioBitstream::iabError
LoadSilentDLC(SMPTE::ImmersiveAudioBitstream::IABAudioDataDLC &iElement,
              SMPTE::ImmersiveAudioBitstream::IABFrameRateType iFrameRate,
              SMPTE::ImmersiveAudioBitstream::IABSampleRateType iSampleRate,
              uint32_t iAudioDataID) {
  std::istringstream stream(
      SilentDLCBytes(iFrameRate, iSampleRate, iAudioDataID));
  SMPTE::ImmersiveAudioBitstream::StreamReader reader(stream);
  return iElement.DeSerialize(reader);
}

#endif // SILENT_DLC_H
