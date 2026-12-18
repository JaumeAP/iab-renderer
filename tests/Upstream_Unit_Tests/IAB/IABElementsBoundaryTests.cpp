/*======================================================================*
    Copyright (c) 2015-2023 DTS, Inc. and its affiliates.

    Redistribution and use in source and binary forms, with or without
 modification, are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice,
 this list of conditions and the following disclaimer.

    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    3. Neither the name of the copyright holder nor the names of its
 contributors may be used to endorse or promote products derived from this
 software without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
 FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *======================================================================*/

// Input limits of the IAB element parsers, each tested exactly at its boundary:
// the definition nesting depth, the remap element size against its gain count,
// the user data length, and the reuse of the DLC decode buffer.

#include <cstdint>
#include <ios>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABErrors.h"
#include "IABElementsAPI.h"
#include "common/IABElements.h"
#include "IABUtilities.h"

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

// ----------------------------------------------------------------------------
// Definition nesting depth
// ----------------------------------------------------------------------------

// Implementation limit of the parser (kMaxDefinitionNestingDepth in
// IABElements.cpp), not a value of ST 2098-2: 16 levels of bed sub-element
// nesting. A chain of N bed definitions, each the sub-element of the previous,
// parses with nesting depth N - 1, so 17 beds are the deepest accepted and 18
// the first refused.
iabError ParseBedChain(uint32_t iBedCount) {
  IABBedDefinition *bed = new IABBedDefinition(kIABFrameRate_24FPS);
  for (uint32_t i = 1; i < iBedCount; i++) {
    IABBedDefinition *parent = new IABBedDefinition(kIABFrameRate_24FPS);
    REQUIRE((parent->AddSubElement(bed)) == (kIABNoError));
    bed = parent;
  }

  std::stringstream buffer(std::stringstream::in | std::stringstream::out |
                           std::stringstream::binary);
  REQUIRE((bed->Serialize(buffer)) == (kIABNoError));
  delete bed;

  buffer.seekg(0, std::ios::beg);
  StreamReader reader(buffer);
  IABBedDefinition parsed(kIABFrameRate_24FPS);
  return parsed.DeSerialize(reader);
}

TEST_CASE("IABElementsBoundary.BedNestingAtLimitIsAccepted") {
  CHECK((ParseBedChain(17)) == (kIABNoError));
}

TEST_CASE("IABElementsBoundary.BedNestingOneBeyondLimitIsRefused") {
  CHECK((ParseBedChain(18)) == (kIABParserParsingError));
}

// ----------------------------------------------------------------------------
// Bed remap: gain bits against the declared element size
// ----------------------------------------------------------------------------

// Serializes a valid square remap (n sources, n destinations) and rewrites the
// declared element size. Both the element ID and the size take one byte here,
// so the size is the second byte of the stream.
// The parameter order is part of the existing interface.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
std::string RemapBytes(uint16_t iChannels, uint8_t iDeclaredSize) {
  std::vector<IABChannelIDType> const destinations = {
      kIABChannelID_Left, kIABChannelID_Center, kIABChannelID_Right,
      kIABChannelID_LFE};

  IABBedRemap packer(iChannels, iChannels, kIABFrameRate_24FPS);
  REQUIRE((packer.SetMetadataID(1)) == (kIABNoError));
  REQUIRE((packer.SetRemapUseCase(kIABUseCase_5_1)) == (kIABNoError));

  std::vector<IABBedRemapSubBlock *> subBlocks;
  for (uint16_t b = 0; b < 2; b++) {
    IABBedRemapSubBlock *subBlock =
        new IABBedRemapSubBlock(iChannels, iChannels);
    REQUIRE((subBlock->SetRemapInfoExists(1)) == (kIABNoError));

    std::vector<IABRemapCoeff *> coeffs;
    for (uint16_t d = 0; d < iChannels; d++) {
      IABRemapCoeff *coeff = new IABRemapCoeff();
      std::vector<IABGain> const gains(iChannels);
      REQUIRE((coeff->setDestinationChannelID(destinations[d])) ==
              (kIABNoError));
      REQUIRE((coeff->setRemapCoeffVector(gains)) == (kIABNoError));
      coeffs.push_back(coeff);
    }
    REQUIRE((subBlock->SetRemapCoeffArray(coeffs)) == (kIABNoError));
    subBlocks.push_back(subBlock);
  }
  packer.SetRemapSubBlocks(subBlocks);

  std::stringstream buffer(std::stringstream::in | std::stringstream::out |
                           std::stringstream::binary);
  REQUIRE((packer.Serialize(buffer)) == (kIABNoError));

  std::string bytes = buffer.str();
  REQUIRE((bytes.size()) > (2u));
  bytes[1] = static_cast<char>(iDeclaredSize);
  return bytes;
}

iabError ParseRemap(std::string const &iBytes, uint16_t iChannels) {
  std::stringstream buffer(iBytes, std::stringstream::in |
                                       std::stringstream::out |
                                       std::stringstream::binary);
  StreamReader reader(buffer);
  IABBedRemap parsed(iChannels, iChannels, kIABFrameRate_24FPS);
  return parsed.DeSerialize(reader);
}

// 2 sources x 2 destinations: 2 * 2 * 2 = 8 gain bits, a declared size of 1
// byte = 8 bits. The bound is "more than", so equal is accepted.
TEST_CASE("IABElementsBoundary.RemapGainBitsEqualToSizeBitsAreAccepted") {
  CHECK((ParseRemap(RemapBytes(2, 1), 2)) == (kIABNoError));
}

// 4 x 4: 4 * 4 * 2 = 32 gain bits are exactly 4 bytes. 3 bytes = 24 bits is one
// byte too small and is refused.
TEST_CASE("IABElementsBoundary.RemapGainBitsBeyondSizeBitsAreRefused") {
  CHECK((ParseRemap(RemapBytes(4, 3), 4)) == (kIABParserIABBedRemapError));
}

TEST_CASE("IABElementsBoundary.RemapGainBitsEqualToSizeBitsFourByFour") {
  CHECK((ParseRemap(RemapBytes(4, 4), 4)) == (kIABNoError));
}

// ----------------------------------------------------------------------------
// User data: length boundaries
// ----------------------------------------------------------------------------

// ST 2098-2 user data: 16-byte user ID followed by the user data bytes.
std::vector<uint8_t> UserDataPattern(size_t iLength) {
  std::vector<uint8_t> data(iLength);
  for (size_t i = 0; i < iLength; i++) {
    data[i] = static_cast<uint8_t>(i % 251);
  }
  return data;
}

// The payload is read in chunks of 64 KiB: a payload of 70000 bytes needs a
// second chunk, and it must arrive whole.
TEST_CASE("IABElementsBoundary.UserDataLongerThanOneChunkRoundTrips") {
  uint8_t const userID[16] = {0x06, 0x0E, 0x2B, 0x34, 0x04, 0x01, 0x01, 0x0D,
                              0x0F, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
  std::vector<uint8_t> const data = UserDataPattern(70000);

  IABUserData packer;
  REQUIRE((packer.SetUserID(userID)) == (kIABNoError));
  REQUIRE((packer.SetUserDataBytes(data)) == (kIABNoError));

  std::stringstream buffer(std::stringstream::in | std::stringstream::out |
                           std::stringstream::binary);
  REQUIRE((packer.Serialize(buffer)) == (kIABNoError));
  buffer.seekg(0, std::ios::beg);
  StreamReader reader(buffer);

  IABUserData parsed;
  REQUIRE((parsed.DeSerialize(reader)) == (kIABNoError));

  std::vector<uint8_t> parsedData;
  parsed.GetUserDataBytes(parsedData);
  REQUIRE((parsedData.size()) == (data.size()));
  CHECK((parsedData) == (data));
}

// A declared element size of 0xFFFFFFFE (the largest the size field codes, as
// 0xFFFFFFFF is its escape value) leaves 0xFFFFFFEE user data bytes, which fit
// the 32-bit length: parsing starts, clears the previous bytes, and the read
// then fails on the short stream. Plex coding of the stream: element ID 0x101
// as 0xFF 0x01 0x01, size as 0xFF 0xFF 0xFF then the 4 bytes FF FF FF FE.
TEST_CASE("IABElementsBoundary.UserDataLargestSizeClearsOldBytesThenFails") {
  std::string bytes = {'\xFF', '\x01', '\x01', '\xFF', '\xFF',
                       '\xFF', '\xFF', '\xFF', '\xFF', '\xFE'};
  bytes += std::string(16, '\x07'); // user ID, then no user data at all

  IABUserData parsed;
  REQUIRE((parsed.SetUserDataBytes(UserDataPattern(5))) == (kIABNoError));

  std::stringstream buffer(bytes, std::stringstream::in |
                                      std::stringstream::out |
                                      std::stringstream::binary);
  StreamReader reader(buffer);
  CHECK((parsed.DeSerialize(reader)) == (kIABParserIABUserDataError));

  // Pins the current behaviour, not a requirement of the specification: the
  // old bytes are cleared before the read that fails.
  std::vector<uint8_t> parsedData;
  parsed.GetUserDataBytes(parsedData);
  CHECK((parsedData.size()) == (0u));
}

// ----------------------------------------------------------------------------
// DLC decode buffer: a 48k decode before a 96k decode of the same element
// ----------------------------------------------------------------------------

TEST_CASE("IABElementsBoundary.DlcDecodeGrowsBufferFrom48kTo96k") {
  uint32_t const samples96k =
      GetIABNumFrameSamples(kIABFrameRate_24FPS, kIABSampleRate_96000Hz);
  uint32_t const samples48k =
      GetIABNumFrameSamples(kIABFrameRate_24FPS, kIABSampleRate_48000Hz);
  REQUIRE((samples96k) == (2 * samples48k));

  IABAudioDataDLC *dlc =
      dynamic_cast<IABAudioDataDLC *>(IABAudioDataDLCInterface::Create(
          kIABFrameRate_24FPS, kIABSampleRate_96000Hz));
  REQUIRE((nullptr != dlc));
  REQUIRE((dlc->SetDLCSampleRate(kIABSampleRate_96000Hz)) == (kIABNoError));

  // Silence in, so silence out at both rates
  std::vector<int32_t> silence(samples96k, 0);
  REQUIRE((dlc->EncodeMonoPCMToDLC(silence.data(), samples96k)) ==
          (kIABNoError));

  std::vector<int32_t> out48k(samples48k, 7);
  REQUIRE((dlc->DecodeDLCToMonoPCM(out48k.data(), samples48k,
                                   kIABSampleRate_48000Hz)) == (kIABNoError));
  CHECK((out48k) == (std::vector<int32_t>(samples48k, 0)));

  std::vector<int32_t> out96k(samples96k, 7);
  REQUIRE((dlc->DecodeDLCToMonoPCM(out96k.data(), samples96k,
                                   kIABSampleRate_96000Hz)) == (kIABNoError));
  CHECK((out96k) == (std::vector<int32_t>(samples96k, 0)));

  delete dlc;
}

} // namespace
