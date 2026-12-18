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

// Unit tests for the memory-buffer and std::istream/std::ostream
// specializations of CommonStream::BitStreamReaderT and BitStreamWriterT
// (BitStreamReaderT.cpp, BitStreamWriterT.cpp). The file-stream specializations
// are covered by the other BitStream tests. Bits are packed most significant
// first.

#include <cstdio>
#include <catch2/catch_test_macros.hpp>
#include "commonstream/bitstream/BitStreamStateT.h"
#include "commonstream/stream/StreamDefines.h"
#include "selfcheck_format.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ostream>
#include <istream>
#include <sstream>
#include <string>

#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef BitStreamWriterT<RawOStream> BufferBitWriter;
typedef BitStreamReaderT<RawIStream> BufferBitReader;

// ---- Writer on a memory buffer

TEST_CASE("BitStreamRawBufferTests: WriterRejectsMissingBufferOrLength") {
  char buf[4];
  BufferBitWriter writer;
  CHECK((writer.buffer() == nullptr));
  CHECK((writer.Init(static_cast<char *>(nullptr), 4)) == (CMNSTRM_PARAMS_BAD));
  CHECK((writer.Init(buf, 0)) == (CMNSTRM_PARAMS_BAD));
}

TEST_CASE("BitStreamRawBufferTests: WriterPacksBitsMostSignificantFirst") {
  unsigned char buf[4] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  if (writer.buffer() != reinterpret_cast<char *>(buf)) {
    FAIL_CHECK(SelfcheckFormat("buffer not used"));
    return;
  }

  CHECK((writer.write(static_cast<uint8_t>(0x5), 3)) == (CMNSTRM_OK));  // 101
  CHECK((writer.write(static_cast<uint8_t>(0x19), 5)) == (CMNSTRM_OK)); // 11001
  CHECK((writer.write(static_cast<uint16_t>(0xABC), 12)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (20u));

  // align pads the open byte with zero bits.
  CHECK((writer.align()) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (24u));
  CHECK((buf[0]) == (0xB9));
  CHECK((buf[1]) == (0xAB));
  CHECK((buf[2]) == (0xC0));

  // Aligned already: align and flush write nothing.
  CHECK((writer.flush()) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (24u));
}

TEST_CASE("BitStreamRawBufferTests: WriterFullWidthValues") {
  unsigned char buf[16] = {0};
  BufferBitWriter writer(buf, sizeof(buf));

  CHECK((writer.write(true)) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0x7F), 7)) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint32_t>(0x12345678u))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<int16_t>(-2))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint64_t>(0x0102030405060708ull))) ==
        (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (120u));

  const unsigned char expected[15] = {0xFF, 0x12, 0x34, 0x56, 0x78,
                                      0xFF, 0xFE, 0x01, 0x02, 0x03,
                                      0x04, 0x05, 0x06, 0x07, 0x08};
  CHECK((memcmp(buf, expected, sizeof(expected))) == (0));
}

TEST_CASE(
    "BitStreamRawBufferTests: WriterRejectsTooManyBitsAndIgnoresZeroBits") {
  char buf[8] = {0};
  BufferBitWriter writer(buf, sizeof(buf));

  CHECK((writer.write(static_cast<uint8_t>(0), 9)) == (CMNSTRM_PARAMS_BAD));
  CHECK((writer.write(static_cast<uint16_t>(0), 17)) == (CMNSTRM_PARAMS_BAD));
  CHECK((writer.write(static_cast<uint32_t>(0), 33)) == (CMNSTRM_PARAMS_BAD));
  CHECK((writer.write(static_cast<uint8_t>(0xFF), 0)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (0u));
  CHECK((writer.good()));
}

TEST_CASE(
    "BitStreamRawBufferTests: WriterOverflowFlushesPendingBitsAndReportsEof") {
  char buf[1] = {0};
  BufferBitWriter writer(buf, sizeof(buf));

  CHECK((writer.write(static_cast<uint8_t>(0x1), 3)) == (CMNSTRM_OK)); // 001
  CHECK((writer.write(static_cast<uint8_t>(0), 6)) == (CMNSTRM_IO_EOF));
  CHECK((buf[0]) == (0x20));
  CHECK((writer.getBitCount()) == (8u));
  CHECK_FALSE((writer.good()));
  CHECK((writer.eof()));

  writer.reset();
  CHECK((writer.good()));
  CHECK((writer.getBitCount()) == (0u));
  CHECK((writer.write(static_cast<uint8_t>(0xC3))) == (CMNSTRM_OK));
  CHECK((buf[0]) == (static_cast<char>(0xC3)));
}

TEST_CASE("BitStreamRawBufferTests: WriterSkipWritesZeroBits") {
  unsigned char buf[2];
  memset(buf, 0xFF, sizeof(buf));
  BufferBitWriter writer(buf, sizeof(buf));

  CHECK((writer.skip(12)) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0xF), 4)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (16u));
  CHECK((buf[0]) == (0x00));
  CHECK((buf[1]) == (0x0F));
}

TEST_CASE("BitStreamRawBufferTests: WriterShrinkBufferAndIncrementBitCount") {
  char buf[4] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(0))) == (CMNSTRM_OK));

  CHECK((writer.ShrinkBuffer(5)) ==
        (CMNSTRM_IO_FAIL)); // larger than the 4-byte buffer
  writer.clear();
  CHECK((writer.ShrinkBuffer(2)) == (CMNSTRM_OK));
  CHECK((writer.ShrinkBuffer(0)) ==
        (CMNSTRM_IO_FAIL)); // below the 8 bits written
  writer.clear();

  CHECK((writer.IncrementBitCount(4)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (12u));
  CHECK((writer.IncrementBitCount(100)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (16u));
}

TEST_CASE("BitStreamRawBufferTests: WriterStateRoundTripKeepsPartialBits") {
  unsigned char buf[2] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(0xA), 4)) == (CMNSTRM_OK));
  BitStreamStateT<RawOStream> const saved = writer.getState();

  CHECK((writer.write(static_cast<uint8_t>(0x5), 4)) == (CMNSTRM_OK));
  CHECK((buf[0]) == (0xA5));

  writer.setState(saved);
  CHECK((writer.getBitCount()) == (4u));
  CHECK((writer.write(static_cast<uint8_t>(0x3), 4)) == (CMNSTRM_OK));
  CHECK((buf[0]) == (0xA3));
  CHECK((writer.getBitCount()) == (8u));
}

TEST_CASE("BitStreamRawBufferTests: WriterByteArraysAlignedAndUnaligned") {
  unsigned char buf[8] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  const uint8_t bytes[2] = {0x12, 0x34};

  // Unaligned: the bytes follow the 4 bits already written.
  CHECK((writer.write(static_cast<uint8_t>(0xF), 4)) == (CMNSTRM_OK));
  CHECK((writer.write(bytes, 2)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (20u));

  // writeAligned pads to the byte boundary first.
  const uint8_t one = 0x42;
  CHECK((writer.writeAligned(&one, 1)) == (CMNSTRM_OK));
  CHECK((writer.getBitCount()) == (32u));

  const unsigned char expected[4] = {0xF1, 0x23, 0x40, 0x42};
  CHECK((memcmp(buf, expected, sizeof(expected))) == (0));
}

TEST_CASE(
    "BitStreamRawBufferTests: WriterCopyOwnsItsStorageAndKeepsPartialBits") {
  unsigned char buf[2] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(0xA), 4)) == (CMNSTRM_OK));

  BufferBitWriter copy(writer);
  if (copy.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("copy has no buffer"));
    return;
  }
  CHECK((copy.buffer() != reinterpret_cast<char *>(buf)));
  CHECK((copy.getBitCount()) == (4u));
  CHECK((copy.write(static_cast<uint8_t>(0x6), 4)) == (CMNSTRM_OK));
  CHECK((copy.buffer()[0]) == (static_cast<char>(0xA6)));
  CHECK((buf[0]) == (0));
}

TEST_CASE("BitStreamRawBufferTests: WriterAssignment") {
  char source[2] = {0};
  BufferBitWriter writer(source, sizeof(source));
  CHECK((writer.write(static_cast<uint8_t>(0x9C))) == (CMNSTRM_OK));

  // Target without a stream: gets its own copy.
  BufferBitWriter fresh;
  fresh = writer;
  if (fresh.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no buffer"));
    return;
  }
  CHECK((fresh.buffer() != source));
  CHECK((fresh.getBitCount()) == (8u));
  CHECK((fresh.buffer()[0]) == (static_cast<char>(0x9C)));

  // Target with a large enough buffer: the content is copied into that buffer.
  char target[4] = {0};
  BufferBitWriter reused(target, sizeof(target));
  reused = writer;
  CHECK((reused.buffer() == target));
  CHECK((target[0]) == (static_cast<char>(0x9C)));
  CHECK((reused.getBitCount()) == (8u));

  BufferBitWriter const &alias = reused;
  reused = alias;
  CHECK((reused.getBitCount()) == (8u));
}

TEST_CASE(
    "BitStreamRawBufferTests: WriterAssignedFromAnEmptyWriterBecomesEmpty") {
  char buf[2] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(0x3), 2)) == (CMNSTRM_OK));

  BufferBitWriter const empty;
  writer = empty;
  CHECK((writer.buffer() == nullptr));
  CHECK((writer.getBitCount()) == (0u));

  // Usable again after a new Init.
  CHECK((writer.Init(buf, sizeof(buf))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0x7E))) == (CMNSTRM_OK));
  CHECK((buf[0]) == (0x7E));
}

TEST_CASE("BitStreamRawBufferTests: WriterDumpBufferAscii") {
  char buf[4] = {0};
  BufferBitWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint16_t>(0xA1B2))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0xC), 4)) == (CMNSTRM_OK));

  char *text = nullptr;
  size_t size = 0;
  // clang-tidy maps this to a private platform header instead of the public
  // one. NOLINTNEXTLINE(misc-include-cleaner)
  FILE *out = open_memstream(&text, &size);
  if (out == nullptr) {
    FAIL_CHECK(SelfcheckFormat("open_memstream failed"));
    return;
  }
  writer.dump_buffer_ascii(out);
  (void)fclose(out);

  // (20 bits + 7) / 8 = 3 bytes; the third one is still in the bit buffer, not
  // in the stream.
  CHECK((std::string("\na1 b2 00 \n") == std::string(text, size)));
  free(text);

  BufferBitWriter empty;
  empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

TEST_CASE("BitStreamRawBufferTests: ReaderRejectsMissingBufferOrLength") {
  const char buf[4] = {0};
  BufferBitReader reader;
  CHECK((reader.buffer() == nullptr));
  CHECK((reader.Init(static_cast<const char *>(nullptr), 4)) ==
        (CMNSTRM_PARAMS_BAD));
  CHECK((reader.Init(buf, 0)) == (CMNSTRM_PARAMS_BAD));
}

TEST_CASE("BitStreamRawBufferTests: ReaderReadsBitFieldsPeeksAndAligns") {
  const unsigned char data[4] = {0xB9, 0xAB, 0xC0, 0x80};
  BufferBitReader reader(data, sizeof(data));
  if (reader.buffer() != reinterpret_cast<const char *>(data)) {
    FAIL_CHECK(SelfcheckFormat("buffer not used"));
    return;
  }

  uint8_t u8 = 0;
  CHECK((reader.read(u8, 3)) == (CMNSTRM_OK));
  CHECK((u8) == (0x5));
  CHECK((reader.read(u8, 5)) == (CMNSTRM_OK));
  CHECK((u8) == (0x19));

  uint16_t u16 = 0;
  CHECK((reader.peek(u16, 12)) == (CMNSTRM_OK));
  CHECK((u16) == (0xABC));
  CHECK((reader.getBitCount()) == (8u));
  CHECK((reader.read(u16, 12)) == (CMNSTRM_OK));
  CHECK((u16) == (0xABC));
  CHECK((reader.getBitCount()) == (20u));

  CHECK((reader.align()) == (CMNSTRM_OK));
  CHECK((reader.getBitCount()) == (24u));
  bool flag = false;
  CHECK((reader.read(flag)) == (CMNSTRM_OK));
  CHECK((flag));
}

TEST_CASE("BitStreamRawBufferTests: ReaderFullWidthValues") {
  const unsigned char data[15] = {0xFF, 0x12, 0x34, 0x56, 0x78,
                                  0xFF, 0xFE, 0x01, 0x02, 0x03,
                                  0x04, 0x05, 0x06, 0x07, 0x08};
  BufferBitReader reader(data, sizeof(data));

  uint8_t u8 = 0;
  uint32_t u32 = 0;
  int16_t i16 = 0;
  uint64_t u64 = 0;
  CHECK((reader.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (0xFF));
  CHECK((reader.read(u32)) == (CMNSTRM_OK));
  CHECK((u32) == (0x12345678u));
  CHECK((reader.read(i16)) == (CMNSTRM_OK));
  CHECK((i16) == (-2));
  CHECK((reader.read(u64)) == (CMNSTRM_OK));
  CHECK((u64) == (0x0102030405060708ull));
  CHECK((reader.getBitCount()) == (120u));
}

TEST_CASE("BitStreamRawBufferTests: ReaderReportsEofPastTheEnd") {
  const char data[1] = {0x5A};
  BufferBitReader reader(data, sizeof(data));

  uint16_t u16 = 0;
  CHECK((reader.read(u16, 12)) == (CMNSTRM_IO_EOF));
  CHECK((reader.getBitCount()) == (0u));
  CHECK_FALSE((reader.good()));

  reader.reset();
  CHECK((reader.good()));
  uint8_t u8 = 0;
  CHECK((reader.read(u8, 8)) == (CMNSTRM_OK));
  CHECK((u8) == (0x5A));
}

TEST_CASE("BitStreamRawBufferTests: ReaderByteArraysAlignedAndUnaligned") {
  const unsigned char data[4] = {0xF1, 0x23, 0x40, 0x42};
  BufferBitReader reader(data, sizeof(data));

  uint8_t nibble = 0;
  CHECK((reader.read(nibble, 4)) == (CMNSTRM_OK));
  CHECK((nibble) == (0xF));

  // Unaligned: each byte is assembled across the byte boundary.
  uint8_t bytes[2] = {0};
  CHECK((reader.read(bytes, 2)) == (CMNSTRM_OK));
  CHECK((bytes[0]) == (0x12));
  CHECK((bytes[1]) == (0x34));
  CHECK((reader.read(bytes, 0)) == (CMNSTRM_PARAMS_BAD));

  BufferBitReader aligned(data, sizeof(data));
  CHECK((aligned.read(nibble, 3)) == (CMNSTRM_OK));
  uint8_t one = 0;
  CHECK((aligned.readAligned(&one, 1)) == (CMNSTRM_OK));
  CHECK((one) == (0x23));
}

TEST_CASE("BitStreamRawBufferTests: ReaderSkip") {
  const unsigned char data[2] = {0x00, 0x0F};
  BufferBitReader reader(data, sizeof(data));

  CHECK((reader.skip(static_cast<BitCount_t>(12))) == (CMNSTRM_OK));
  CHECK((reader.getBitCount()) == (12u));
  uint8_t u8 = 0;
  CHECK((reader.read(u8, 4)) == (CMNSTRM_OK));
  CHECK((u8) == (0xF));

  BufferBitReader small(data, sizeof(data));
  CHECK((small.skip(static_cast<uint8_t>(4))) == (CMNSTRM_OK));
  CHECK((small.getBitCount()) == (4u));
}

TEST_CASE(
    "BitStreamRawBufferTests: ReaderSkipAlignedAlignsThenSkipsWholeBytes") {
  const unsigned char data[4] = {0xA0, 0x11, 0x22, 0x33};
  BufferBitReader reader(data, sizeof(data));

  uint8_t u8 = 0;
  CHECK((reader.read(u8, 3)) == (CMNSTRM_OK));
  CHECK((reader.skipAligned(2)) == (CMNSTRM_OK));
  CHECK((reader.getBitCount()) == (24u));
  CHECK((reader.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (0x33));

  // Already aligned: only the bytes are skipped.
  BufferBitReader aligned(data, sizeof(data));
  CHECK((aligned.skipAligned(1)) == (CMNSTRM_OK));
  CHECK((aligned.getBitCount()) == (8u));
  CHECK((aligned.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (0x11));
}

TEST_CASE("BitStreamRawBufferTests: ReaderCopyAndAssignmentKeepPartialBits") {
  const unsigned char data[2] = {0xB9, 0x00};
  BufferBitReader reader(data, sizeof(data));
  uint8_t u8 = 0;
  CHECK((reader.read(u8, 3)) == (CMNSTRM_OK));

  BufferBitReader copy(reader);
  if (copy.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("copy has no buffer"));
    return;
  }
  CHECK((copy.buffer() != reinterpret_cast<const char *>(data)));
  CHECK((copy.getBitCount()) == (3u));
  CHECK((copy.read(u8, 5)) == (CMNSTRM_OK));
  CHECK((u8) == (0x19));

  // Target without a stream: gets its own copy.
  BufferBitReader fresh;
  fresh = reader;
  if (fresh.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no buffer"));
    return;
  }
  CHECK((fresh.getBitCount()) == (3u));
  CHECK((fresh.read(u8, 5)) == (CMNSTRM_OK));
  CHECK((u8) == (0x19));

  // Target with a smaller buffer: new storage of the source's size.
  const char tiny[1] = {0};
  BufferBitReader smaller(tiny, sizeof(tiny));
  smaller = reader;
  CHECK((smaller.buffer() != tiny));
  CHECK((smaller.read(u8, 5)) == (CMNSTRM_OK));
  CHECK((u8) == (0x19));

  BufferBitReader const &alias = smaller;
  smaller = alias;
  CHECK((smaller.getBitCount()) == (8u));
}

TEST_CASE(
    "BitStreamRawBufferTests: ReaderAssignedFromAnEmptyReaderBecomesEmpty") {
  const char data[2] = {5, 6};
  BufferBitReader reader(data, sizeof(data));
  uint8_t u8 = 0;
  CHECK((reader.read(u8, 4)) == (CMNSTRM_OK));

  BufferBitReader const empty;
  reader = empty;
  CHECK((reader.buffer() == nullptr));
  CHECK((reader.getBitCount()) == (0u));
}

// ---- std::ostream and std::istream specializations

TEST_CASE("BitStreamRawBufferTests: StdStreamsRoundTrip") {
  std::ostringstream out;
  {
    BitStreamWriterT<std::ostream> writer(out);
    CHECK((writer.write(static_cast<uint8_t>(0x5), 3)) == (CMNSTRM_OK));
    CHECK((writer.write(static_cast<uint16_t>(0x1FFF), 13)) == (CMNSTRM_OK));
    CHECK((writer.write(static_cast<uint8_t>(0x1), 2)) == (CMNSTRM_OK));
    CHECK((writer.flush()) == (CMNSTRM_OK));
    CHECK((writer.getBitCount()) == (24u));
  }
  const std::string bytes = out.str();
  CHECK((bytes.size()) == (3u));
  if (bytes.size() < 3) {
    return;
  }
  CHECK((static_cast<unsigned char>(bytes[0])) == (0xBF));
  CHECK((static_cast<unsigned char>(bytes[1])) == (0xFF));
  CHECK((static_cast<unsigned char>(bytes[2])) == (0x40));

  std::istringstream in(bytes);
  BitStreamReaderT<std::istream> reader(in);
  uint8_t u8 = 0;
  uint16_t u16 = 0;
  CHECK((reader.read(u8, 3)) == (CMNSTRM_OK));
  CHECK((u8) == (0x5));
  CHECK((reader.read(u16, 13)) == (CMNSTRM_OK));
  CHECK((u16) == (0x1FFF));
  CHECK((reader.read(u8, 2)) == (CMNSTRM_OK));
  CHECK((u8) == (0x1));
  CHECK((reader.getBitCount()) == (18u));
}
