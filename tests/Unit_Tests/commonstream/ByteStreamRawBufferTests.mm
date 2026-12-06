/*======================================================================*
    Copyright (c) 2015-2023 DTS, Inc. and its affiliates.

    Redistribution and use in source and binary forms, with or without modification,
    are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.

    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    3. Neither the name of the copyright holder nor the names of its contributors
    may be used to endorse or promote products derived from this software without
    specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
    ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
    ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *======================================================================*/

// Unit tests for the memory-buffer and std::istream/std::ostream specializations of
// CommonStream::ByteStreamReaderT and ByteStreamWriterT (ByteStreamReaderT.cpp, ByteStreamWriterT.cpp).
// The file-stream specializations are covered by the other ByteStream tests.

#import <XCTest/XCTest.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "commonstream/bytestream/ByteStreamReaderT.h"
#include "commonstream/bytestream/ByteStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef ByteStreamWriterT<RawOStream> BufferWriter;
typedef ByteStreamReaderT<RawIStream> BufferReader;

@interface ByteStreamRawBufferTests : XCTestCase
@end

@implementation ByteStreamRawBufferTests

// ---- Writer on a memory buffer

- (void)testWriterRejectsMissingBufferOrLength
{
    char buf[4];
    BufferWriter writer;
    XCTAssertTrue(writer.buffer() == nullptr);
    XCTAssertEqual(writer.Init(static_cast<char *>(nullptr), 4), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(writer.Init(buf, 0), CMNSTRM_PARAMS_BAD);
}

- (void)testWriterWritesBigEndianValues
{
    unsigned char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    if (writer.buffer() != reinterpret_cast<char *>(buf)) { XCTFail(@"buffer not used"); return; }

    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xA1)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0x1234)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint32_t>(0x56789ABCu)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(true), CMNSTRM_OK);
    const uint8_t raw[2] = {0xEE, 0xFF};
    XCTAssertEqual(writer.write(raw, 2), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), 10u);

    const unsigned char expected[10] = {0xA1, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0x01, 0xEE, 0xFF};
    XCTAssertEqual(memcmp(buf, expected, sizeof(expected)), 0);
    XCTAssertTrue(writer.good());
}

- (void)testWriterReportsEofWhenTheBufferIsFull
{
    char buf[3] = {0};
    BufferWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.write(static_cast<uint32_t>(0x01020304u)), CMNSTRM_IO_EOF);
    XCTAssertEqual(writer.getByteCount(), 0u);
    XCTAssertFalse(writer.good());
    XCTAssertTrue(writer.eof());

    // reset() clears the error and goes back to the start.
    writer.reset();
    XCTAssertTrue(writer.good());
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0x0A0B)), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), 2u);
    XCTAssertEqual(buf[0], 0x0A);
    XCTAssertEqual(buf[1], 0x0B);
}

- (void)testWriterSkipAndSeek
{
    unsigned char buf[6];
    memset(buf, 0x55, sizeof(buf));
    BufferWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.skip(3), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), 3u);
    XCTAssertEqual(buf[0], 0);
    XCTAssertEqual(buf[2], 0);
    XCTAssertEqual(buf[3], 0x55);

    XCTAssertEqual(writer.seek(1), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x77)), CMNSTRM_OK);
    XCTAssertEqual(buf[1], 0x77);
}

- (void)testWriterShrinkBufferAndIncrementByteCount
{
    char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint32_t>(0)), CMNSTRM_OK);

    // The limit is kept as CHAR_BIT times the buffer length (ByteStreamWriterT.cpp, Init).
    XCTAssertEqual(writer.ShrinkBuffer(17), CMNSTRM_IO_FAIL);
    writer.clear();
    XCTAssertEqual(writer.ShrinkBuffer(8), CMNSTRM_OK);
    XCTAssertEqual(writer.ShrinkBuffer(0), CMNSTRM_IO_FAIL);
    writer.clear();

    XCTAssertEqual(writer.IncrementByteCount(10), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), 14u);
    XCTAssertEqual(writer.IncrementByteCount(1000), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), static_cast<ByteCount_t>(8 * CHAR_BIT));
}

- (void)testWriterSeekBackOverwritesAndKeepsCounting
{
    char buf[8] = {0};
    BufferWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0x0102)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint32_t>(0x03040506u)), CMNSTRM_OK);
    XCTAssertEqual(writer.getByteCount(), 6u);

    // seek moves the write position only; the byte count keeps growing.
    XCTAssertEqual(writer.seek(2), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x99)), CMNSTRM_OK);
    XCTAssertEqual(buf[2], static_cast<char>(0x99));
    XCTAssertEqual(buf[3], 0x04);
    XCTAssertEqual(writer.getByteCount(), 7u);
}

- (void)testWriterCopyOwnsItsStorage
{
    char buf[4] = {0};
    BufferWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x11)), CMNSTRM_OK);

    BufferWriter copy(writer);
    if (copy.buffer() == nullptr) { XCTFail(@"copy has no buffer"); return; }
    XCTAssertTrue(copy.buffer() != buf);
    XCTAssertEqual(copy.getByteCount(), 1u);
    XCTAssertEqual(copy.write(static_cast<uint8_t>(0x22)), CMNSTRM_OK);
    XCTAssertEqual(copy.buffer()[1], 0x22);
    XCTAssertEqual(buf[1], 0);
}

- (void)testWriterAssignment
{
    char source[4] = {0};
    BufferWriter writer(source, sizeof(source));
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0x3344)), CMNSTRM_OK);

    // Target without a stream: gets its own copy.
    BufferWriter fresh;
    fresh = writer;
    if (fresh.buffer() == nullptr) { XCTFail(@"no buffer"); return; }
    XCTAssertTrue(fresh.buffer() != source);
    XCTAssertEqual(fresh.getByteCount(), 2u);
    XCTAssertEqual(fresh.buffer()[0], 0x33);

    // Target with a large enough buffer: the content is copied into that buffer.
    char target[8] = {0};
    BufferWriter reused(target, sizeof(target));
    reused = writer;
    XCTAssertTrue(reused.buffer() == target);
    XCTAssertEqual(target[0], 0x33);
    XCTAssertEqual(target[1], 0x44);
    XCTAssertEqual(reused.getByteCount(), 2u);

    BufferWriter &alias = reused;
    reused = alias;
    XCTAssertEqual(reused.getByteCount(), 2u);
}

- (void)testWriterAssignedFromAnEmptyWriterBecomesEmpty
{
    char buf[4] = {0};
    BufferWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(1)), CMNSTRM_OK);

    BufferWriter empty;
    writer = empty;
    XCTAssertTrue(writer.buffer() == nullptr);
    XCTAssertEqual(writer.getByteCount(), 0u);

    // Usable again after a new Init.
    XCTAssertEqual(writer.Init(buf, sizeof(buf)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(2)), CMNSTRM_OK);
    XCTAssertEqual(buf[0], 2);
}

- (void)testWriterDumpBufferAscii
{
    char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    for (uint8_t i = 0; i < 16; i++)
    {
        XCTAssertEqual(writer.write(static_cast<uint8_t>(0xF0 + i)), CMNSTRM_OK);
    }

    char *text = nullptr;
    size_t size = 0;
    FILE *out = open_memstream(&text, &size);
    if (out == nullptr) { XCTFail(@"open_memstream failed"); return; }
    writer.dump_buffer_ascii(out);
    fclose(out);

    // It prints (byteCount + 7) / 8 bytes: 2 of the 16 written.
    XCTAssertTrue(std::string("\nf0 f1 \n") == std::string(text, size));
    free(text);

    BufferWriter empty;
    empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

- (void)testReaderRejectsMissingBufferOrLength
{
    const char buf[4] = {0};
    BufferReader reader;
    XCTAssertTrue(reader.buffer() == nullptr);
    XCTAssertEqual(reader.Init(static_cast<const char *>(nullptr), 4), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(reader.Init(buf, 0), CMNSTRM_PARAMS_BAD);
}

- (void)testReaderReadsBigEndianValuesAndPeeks
{
    const unsigned char data[9] = {0x12, 0x34, 0xAB, 0x01, 0x02, 0x03, 0x04, 0x01, 0x7F};
    BufferReader reader(data, sizeof(data));
    if (reader.buffer() != reinterpret_cast<const char *>(data)) { XCTFail(@"buffer not used"); return; }

    uint16_t u16 = 0;
    XCTAssertEqual(reader.peek(u16), CMNSTRM_OK);
    XCTAssertEqual(u16, 0x1234);
    XCTAssertEqual(reader.getByteCount(), 0u);
    XCTAssertEqual(reader.getPosition(), 0u);

    XCTAssertEqual(reader.read(u16), CMNSTRM_OK);
    XCTAssertEqual(u16, 0x1234);
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 0xAB);
    uint32_t u32 = 0;
    XCTAssertEqual(reader.read(u32), CMNSTRM_OK);
    XCTAssertEqual(u32, 0x01020304u);
    bool flag = false;
    XCTAssertEqual(reader.read(flag), CMNSTRM_OK);
    XCTAssertTrue(flag);
    XCTAssertEqual(reader.getByteCount(), 8u);
    XCTAssertEqual(reader.getPosition(), 8u);
}

- (void)testReaderReportsEofPastTheEnd
{
    const char data[3] = {1, 2, 3};
    BufferReader reader(data, sizeof(data));

    uint32_t u32 = 0;
    XCTAssertEqual(reader.read(u32), CMNSTRM_IO_EOF);
    XCTAssertEqual(reader.getByteCount(), 0u);
    XCTAssertFalse(reader.good());

    reader.reset();
    XCTAssertTrue(reader.good());
    uint8_t bytes[3] = {0};
    XCTAssertEqual(reader.read(bytes, 3), CMNSTRM_OK);
    XCTAssertEqual(bytes[2], 3);
    XCTAssertEqual(reader.read(bytes, 0), CMNSTRM_PARAMS_BAD);
}

- (void)testReaderSkipAndSeek
{
    const char data[6] = {10, 20, 30, 40, 50, 60};
    BufferReader reader(data, sizeof(data));

    XCTAssertEqual(reader.skip(2), CMNSTRM_OK);
    XCTAssertEqual(reader.getByteCount(), 2u);

    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 30);

    // seek moves the read position only; the byte count keeps growing.
    XCTAssertEqual(reader.seek(2), CMNSTRM_OK);
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 30);
    XCTAssertEqual(reader.getByteCount(), 4u);
}

- (void)testReaderCopyAndAssignment
{
    const char data[4] = {1, 2, 3, 4};
    BufferReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);

    BufferReader copy(reader);
    if (copy.buffer() == nullptr) { XCTFail(@"copy has no buffer"); return; }
    XCTAssertTrue(copy.buffer() != data);
    XCTAssertEqual(copy.getByteCount(), 1u);
    XCTAssertEqual(copy.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 2);

    // Target without a stream: gets its own copy.
    BufferReader fresh;
    fresh = reader;
    if (fresh.buffer() == nullptr) { XCTFail(@"no buffer"); return; }
    XCTAssertEqual(fresh.getByteCount(), 1u);
    XCTAssertEqual(fresh.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 2);

    // Target with a smaller buffer: new storage of the source's size.
    const char small[2] = {9, 9};
    BufferReader smaller(small, sizeof(small));
    smaller = reader;
    XCTAssertTrue(smaller.buffer() != small);
    XCTAssertEqual(smaller.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 2);

    BufferReader &alias = smaller;
    smaller = alias;
    XCTAssertEqual(smaller.getByteCount(), 2u);
}

- (void)testReaderAssignedFromAnEmptyReaderBecomesEmpty
{
    const char data[2] = {5, 6};
    BufferReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);

    BufferReader empty;
    reader = empty;
    XCTAssertTrue(reader.buffer() == nullptr);
    XCTAssertEqual(reader.getByteCount(), 0u);
}

// ---- std::ostream and std::istream specializations

- (void)testStdStreamsRoundTrip
{
    std::ostringstream out;
    {
        ByteStreamWriterT<std::ostream> writer(out);
        XCTAssertEqual(writer.write(static_cast<uint16_t>(0xBEEF)), CMNSTRM_OK);
        XCTAssertEqual(writer.write(static_cast<int32_t>(-2)), CMNSTRM_OK);
        XCTAssertEqual(writer.getByteCount(), 6u);
    }
    const std::string bytes = out.str();
    XCTAssertEqual(bytes.size(), 6u);
    if (bytes.size() < 2) { return; }
    XCTAssertEqual(static_cast<unsigned char>(bytes[0]), 0xBE);
    XCTAssertEqual(static_cast<unsigned char>(bytes[1]), 0xEF);

    std::istringstream in(bytes);
    ByteStreamReaderT<std::istream> reader(in);
    uint16_t u16 = 0;
    int32_t i32 = 0;
    XCTAssertEqual(reader.read(u16), CMNSTRM_OK);
    XCTAssertEqual(u16, 0xBEEF);
    XCTAssertEqual(reader.read(i32), CMNSTRM_OK);
    XCTAssertEqual(i32, -2);
    XCTAssertEqual(reader.getByteCount(), 6u);
}

@end
