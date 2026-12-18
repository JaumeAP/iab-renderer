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
// specializations of CommonStream::ByteStreamReaderT and ByteStreamWriterT
// (ByteStreamReaderT.cpp, ByteStreamWriterT.cpp). The file-stream
// specializations are covered by the other ByteStream tests.

#include <cstdio>
#include <catch2/catch_test_macros.hpp>
#include "commonstream/stream/StreamDefines.h"
#include "selfcheck_format.h"
#include <cstdint>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ostream>
#include <istream>
#include <sstream>
#include <string>

#include "commonstream/bytestream/ByteStreamReaderT.h"
#include "commonstream/bytestream/ByteStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef ByteStreamWriterT<RawOStream> BufferWriter;
typedef ByteStreamReaderT<RawIStream> BufferReader;

// ---- Writer on a memory buffer

TEST_CASE("ByteStreamRawBufferTests: WriterRejectsMissingBufferOrLength") {
  char buf[4];
  BufferWriter writer;
  CHECK((writer.buffer() == nullptr));
  CHECK((writer.Init(static_cast<char *>(nullptr), 4)) == (CMNSTRM_PARAMS_BAD));
  CHECK((writer.Init(buf, 0)) == (CMNSTRM_PARAMS_BAD));
}

TEST_CASE("ByteStreamRawBufferTests: WriterWritesBigEndianValues") {
  unsigned char buf[16] = {0};
  BufferWriter writer(buf, sizeof(buf));
  if (writer.buffer() != reinterpret_cast<char *>(buf)) {
    FAIL_CHECK(SelfcheckFormat("buffer not used"));
    return;
  }

  CHECK((writer.write(static_cast<uint8_t>(0xA1))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint16_t>(0x1234))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint32_t>(0x56789ABCu))) == (CMNSTRM_OK));
  CHECK((writer.write(true)) == (CMNSTRM_OK));
  const uint8_t raw[2] = {0xEE, 0xFF};
  CHECK((writer.write(raw, 2)) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (10u));

  const unsigned char expected[10] = {0xA1, 0x12, 0x34, 0x56, 0x78,
                                      0x9A, 0xBC, 0x01, 0xEE, 0xFF};
  CHECK((memcmp(buf, expected, sizeof(expected))) == (0));
  CHECK((writer.good()));
}

TEST_CASE("ByteStreamRawBufferTests: WriterReportsEofWhenTheBufferIsFull") {
  char buf[3] = {0};
  BufferWriter writer(buf, sizeof(buf));

  CHECK((writer.write(static_cast<uint32_t>(0x01020304u))) == (CMNSTRM_IO_EOF));
  CHECK((writer.getByteCount()) == (0u));
  CHECK_FALSE((writer.good()));
  CHECK((writer.eof()));

  // reset() clears the error and goes back to the start.
  writer.reset();
  CHECK((writer.good()));
  CHECK((writer.write(static_cast<uint16_t>(0x0A0B))) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (2u));
  CHECK((buf[0]) == (0x0A));
  CHECK((buf[1]) == (0x0B));
}

TEST_CASE("ByteStreamRawBufferTests: WriterSkipAndSeek") {
  unsigned char buf[6];
  memset(buf, 0x55, sizeof(buf));
  BufferWriter writer(buf, sizeof(buf));

  CHECK((writer.skip(3)) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (3u));
  CHECK((buf[0]) == (0));
  CHECK((buf[2]) == (0));
  CHECK((buf[3]) == (0x55));

  CHECK((writer.seek(1)) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0x77))) == (CMNSTRM_OK));
  CHECK((buf[1]) == (0x77));
}

TEST_CASE("ByteStreamRawBufferTests: WriterShrinkBufferAndIncrementByteCount") {
  char buf[16] = {0};
  BufferWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint32_t>(0))) == (CMNSTRM_OK));

  // The limit is kept as CHAR_BIT times the buffer length
  // (ByteStreamWriterT.cpp, Init).
  CHECK((writer.ShrinkBuffer(17)) == (CMNSTRM_IO_FAIL));
  writer.clear();
  CHECK((writer.ShrinkBuffer(8)) == (CMNSTRM_OK));
  CHECK((writer.ShrinkBuffer(0)) == (CMNSTRM_IO_FAIL));
  writer.clear();

  CHECK((writer.IncrementByteCount(10)) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (14u));
  CHECK((writer.IncrementByteCount(1000)) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (static_cast<ByteCount_t>(8 * CHAR_BIT)));
}

TEST_CASE(
    "ByteStreamRawBufferTests: WriterSeekBackOverwritesAndKeepsCounting") {
  char buf[8] = {0};
  BufferWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint16_t>(0x0102))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint32_t>(0x03040506u))) == (CMNSTRM_OK));
  CHECK((writer.getByteCount()) == (6u));

  // seek moves the write position only; the byte count keeps growing.
  CHECK((writer.seek(2)) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(0x99))) == (CMNSTRM_OK));
  CHECK((buf[2]) == (static_cast<char>(0x99)));
  CHECK((buf[3]) == (0x04));
  CHECK((writer.getByteCount()) == (7u));
}

TEST_CASE("ByteStreamRawBufferTests: WriterCopyOwnsItsStorage") {
  char buf[4] = {0};
  BufferWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(0x11))) == (CMNSTRM_OK));

  BufferWriter copy(writer);
  if (copy.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("copy has no buffer"));
    return;
  }
  CHECK((copy.buffer() != buf));
  CHECK((copy.getByteCount()) == (1u));
  CHECK((copy.write(static_cast<uint8_t>(0x22))) == (CMNSTRM_OK));
  CHECK((copy.buffer()[1]) == (0x22));
  CHECK((buf[1]) == (0));
}

TEST_CASE("ByteStreamRawBufferTests: WriterAssignment") {
  char source[4] = {0};
  BufferWriter writer(source, sizeof(source));
  CHECK((writer.write(static_cast<uint16_t>(0x3344))) == (CMNSTRM_OK));

  // Target without a stream: gets its own copy.
  BufferWriter fresh;
  fresh = writer;
  if (fresh.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no buffer"));
    return;
  }
  CHECK((fresh.buffer() != source));
  CHECK((fresh.getByteCount()) == (2u));
  CHECK((fresh.buffer()[0]) == (0x33));

  // Target with a large enough buffer: the content is copied into that buffer.
  char target[8] = {0};
  BufferWriter reused(target, sizeof(target));
  reused = writer;
  CHECK((reused.buffer() == target));
  CHECK((target[0]) == (0x33));
  CHECK((target[1]) == (0x44));
  CHECK((reused.getByteCount()) == (2u));

  BufferWriter const &alias = reused;
  reused = alias;
  CHECK((reused.getByteCount()) == (2u));
}

TEST_CASE(
    "ByteStreamRawBufferTests: WriterAssignedFromAnEmptyWriterBecomesEmpty") {
  char buf[4] = {0};
  BufferWriter writer(buf, sizeof(buf));
  CHECK((writer.write(static_cast<uint8_t>(1))) == (CMNSTRM_OK));

  BufferWriter const empty;
  writer = empty;
  CHECK((writer.buffer() == nullptr));
  CHECK((writer.getByteCount()) == (0u));

  // Usable again after a new Init.
  CHECK((writer.Init(buf, sizeof(buf))) == (CMNSTRM_OK));
  CHECK((writer.write(static_cast<uint8_t>(2))) == (CMNSTRM_OK));
  CHECK((buf[0]) == (2));
}

TEST_CASE("ByteStreamRawBufferTests: WriterDumpBufferAscii") {
  char buf[16] = {0};
  BufferWriter writer(buf, sizeof(buf));
  for (uint8_t i = 0; i < 16; i++) {
    CHECK((writer.write(static_cast<uint8_t>(0xF0 + i))) == (CMNSTRM_OK));
  }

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

  // It prints (byteCount + 7) / 8 bytes: 2 of the 16 written.
  CHECK((std::string("\nf0 f1 \n") == std::string(text, size)));
  free(text);

  BufferWriter empty;
  empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

TEST_CASE("ByteStreamRawBufferTests: ReaderRejectsMissingBufferOrLength") {
  const char buf[4] = {0};
  BufferReader reader;
  CHECK((reader.buffer() == nullptr));
  CHECK((reader.Init(static_cast<const char *>(nullptr), 4)) ==
        (CMNSTRM_PARAMS_BAD));
  CHECK((reader.Init(buf, 0)) == (CMNSTRM_PARAMS_BAD));
}

TEST_CASE("ByteStreamRawBufferTests: ReaderReadsBigEndianValuesAndPeeks") {
  const unsigned char data[9] = {0x12, 0x34, 0xAB, 0x01, 0x02,
                                 0x03, 0x04, 0x01, 0x7F};
  BufferReader reader(data, sizeof(data));
  if (reader.buffer() != reinterpret_cast<const char *>(data)) {
    FAIL_CHECK(SelfcheckFormat("buffer not used"));
    return;
  }

  uint16_t u16 = 0;
  CHECK((reader.peek(u16)) == (CMNSTRM_OK));
  CHECK((u16) == (0x1234));
  CHECK((reader.getByteCount()) == (0u));
  CHECK((reader.getPosition()) == (0u));

  CHECK((reader.read(u16)) == (CMNSTRM_OK));
  CHECK((u16) == (0x1234));
  uint8_t u8 = 0;
  CHECK((reader.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (0xAB));
  uint32_t u32 = 0;
  CHECK((reader.read(u32)) == (CMNSTRM_OK));
  CHECK((u32) == (0x01020304u));
  bool flag = false;
  CHECK((reader.read(flag)) == (CMNSTRM_OK));
  CHECK((flag));
  CHECK((reader.getByteCount()) == (8u));
  CHECK((reader.getPosition()) == (8u));
}

TEST_CASE("ByteStreamRawBufferTests: ReaderReportsEofPastTheEnd") {
  const char data[3] = {1, 2, 3};
  BufferReader reader(data, sizeof(data));

  uint32_t u32 = 0;
  CHECK((reader.read(u32)) == (CMNSTRM_IO_EOF));
  CHECK((reader.getByteCount()) == (0u));
  CHECK_FALSE((reader.good()));

  reader.reset();
  CHECK((reader.good()));
  uint8_t bytes[3] = {0};
  CHECK((reader.read(bytes, 3)) == (CMNSTRM_OK));
  CHECK((bytes[2]) == (3));
  CHECK((reader.read(bytes, 0)) == (CMNSTRM_PARAMS_BAD));
}

TEST_CASE("ByteStreamRawBufferTests: ReaderSkipAndSeek") {
  const char data[6] = {10, 20, 30, 40, 50, 60};
  BufferReader reader(data, sizeof(data));

  CHECK((reader.skip(2)) == (CMNSTRM_OK));
  CHECK((reader.getByteCount()) == (2u));

  uint8_t u8 = 0;
  CHECK((reader.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (30));

  // seek moves the read position only; the byte count keeps growing.
  CHECK((reader.seek(2)) == (CMNSTRM_OK));
  CHECK((reader.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (30));
  CHECK((reader.getByteCount()) == (4u));
}

TEST_CASE("ByteStreamRawBufferTests: ReaderCopyAndAssignment") {
  const char data[4] = {1, 2, 3, 4};
  BufferReader reader(data, sizeof(data));
  uint8_t u8 = 0;
  CHECK((reader.read(u8)) == (CMNSTRM_OK));

  BufferReader copy(reader);
  if (copy.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("copy has no buffer"));
    return;
  }
  CHECK((copy.buffer() != data));
  CHECK((copy.getByteCount()) == (1u));
  CHECK((copy.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (2));

  // Target without a stream: gets its own copy.
  BufferReader fresh;
  fresh = reader;
  if (fresh.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no buffer"));
    return;
  }
  CHECK((fresh.getByteCount()) == (1u));
  CHECK((fresh.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (2));

  // Target with a smaller buffer: new storage of the source's size.
  const char small[2] = {9, 9};
  BufferReader smaller(small, sizeof(small));
  smaller = reader;
  CHECK((smaller.buffer() != small));
  CHECK((smaller.read(u8)) == (CMNSTRM_OK));
  CHECK((u8) == (2));

  BufferReader const &alias = smaller;
  smaller = alias;
  CHECK((smaller.getByteCount()) == (2u));
}

TEST_CASE(
    "ByteStreamRawBufferTests: ReaderAssignedFromAnEmptyReaderBecomesEmpty") {
  const char data[2] = {5, 6};
  BufferReader reader(data, sizeof(data));
  uint8_t u8 = 0;
  CHECK((reader.read(u8)) == (CMNSTRM_OK));

  BufferReader const empty;
  reader = empty;
  CHECK((reader.buffer() == nullptr));
  CHECK((reader.getByteCount()) == (0u));
}

// ---- std::ostream and std::istream specializations

TEST_CASE("ByteStreamRawBufferTests: StdStreamsRoundTrip") {
  std::ostringstream out;
  {
    ByteStreamWriterT<std::ostream> writer(out);
    CHECK((writer.write(static_cast<uint16_t>(0xBEEF))) == (CMNSTRM_OK));
    CHECK((writer.write(static_cast<int32_t>(-2))) == (CMNSTRM_OK));
    CHECK((writer.getByteCount()) == (6u));
  }
  const std::string bytes = out.str();
  CHECK((bytes.size()) == (6u));
  if (bytes.size() < 2) {
    return;
  }
  CHECK((static_cast<unsigned char>(bytes[0])) == (0xBE));
  CHECK((static_cast<unsigned char>(bytes[1])) == (0xEF));

  std::istringstream in(bytes);
  ByteStreamReaderT<std::istream> reader(in);
  uint16_t u16 = 0;
  int32_t i32 = 0;
  CHECK((reader.read(u16)) == (CMNSTRM_OK));
  CHECK((u16) == (0xBEEF));
  CHECK((reader.read(i32)) == (CMNSTRM_OK));
  CHECK((i32) == (-2));
  CHECK((reader.getByteCount()) == (6u));
}
