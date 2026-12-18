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

// Reading a PackedLength: a first byte below 128 is the length itself; a first
// byte 0x80 + n is followed by n + 1 length bytes (big endian). The length
// field is 32 bits, so more than 4 following bytes must be refused.

#include <vector>

#include <catch2/catch_test_macros.hpp>
#include "commonstream/bitstream/BitStreamIOHelpers.h"
#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/stream/StreamDefines.h"
#include "commonstream/stream/StreamTypes.h"

using namespace CommonStream;

namespace {

ReturnCode ReadPackedLength(const std::vector<unsigned char> &iBytes,
                            PackedLength &oLength) {
  BitStreamReaderT<RawIStream> bsr(iBytes.data(), iBytes.size() * 8);
  return read(bsr, oLength);
}

TEST_CASE("BitStreamIOHelpers.PackedLengthOneFollowingByte") {
  // 0x80: 0 + 1 = 1 following byte.
  PackedLength len = {0xDEAD};
  REQUIRE(ReadPackedLength({0x80, 0x05}, len) == CMNSTRM_OK);
  REQUIRE(len.length_ == 5);
}

TEST_CASE("BitStreamIOHelpers.PackedLengthTwoFollowingBytes") {
  // 0x81: 1 + 1 = 2 following bytes, 0x01 0x00 = 256.
  PackedLength len = {0xDEAD};
  REQUIRE(ReadPackedLength({0x81, 0x01, 0x00}, len) == CMNSTRM_OK);
  REQUIRE(len.length_ == 256);
}

TEST_CASE("BitStreamIOHelpers.PackedLengthFourFollowingBytesAccepted") {
  // 0x83: 3 + 1 = 4 following bytes, exactly the size of the length field.
  PackedLength len = {0xDEAD};
  REQUIRE(ReadPackedLength({0x83, 0x01, 0x02, 0x03, 0x04}, len) == CMNSTRM_OK);
  REQUIRE(len.length_ == 0x01020304);
}

TEST_CASE("BitStreamIOHelpers.PackedLengthFiveFollowingBytesRefused") {
  // 0x84: 4 + 1 = 5 following bytes, one more than the length field holds.
  PackedLength len = {0xDEAD};
  REQUIRE(ReadPackedLength({0x84, 0x01, 0x02, 0x03, 0x04, 0x05}, len) ==
          CMNSTRM_PARAMS_BAD);
  REQUIRE(len.length_ == 0);
}

} // namespace
