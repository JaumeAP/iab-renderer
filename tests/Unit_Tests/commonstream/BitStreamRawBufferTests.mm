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
// CommonStream::BitStreamReaderT and BitStreamWriterT (BitStreamReaderT.cpp, BitStreamWriterT.cpp).
// The file-stream specializations are covered by the other BitStream tests.
// Bits are packed most significant first.

#import <XCTest/XCTest.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef BitStreamWriterT<RawOStream> BufferBitWriter;
typedef BitStreamReaderT<RawIStream> BufferBitReader;

@interface BitStreamRawBufferTests : XCTestCase
@end

@implementation BitStreamRawBufferTests

// ---- Writer on a memory buffer

- (void)testWriterRejectsMissingBufferOrLength
{
    char buf[4];
    BufferBitWriter writer;
    XCTAssertTrue(writer.buffer() == nullptr);
    XCTAssertEqual(writer.Init(static_cast<char *>(nullptr), 4), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(writer.Init(buf, 0), CMNSTRM_PARAMS_BAD);
}

- (void)testWriterPacksBitsMostSignificantFirst
{
    unsigned char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    if (writer.buffer() != reinterpret_cast<char *>(buf)) { XCTFail(@"buffer not used"); return; }

    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x5), 3), CMNSTRM_OK);    // 101
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x19), 5), CMNSTRM_OK);   // 11001
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0xABC), 12), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 20u);

    // align pads the open byte with zero bits.
    XCTAssertEqual(writer.align(), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 24u);
    XCTAssertEqual(buf[0], 0xB9);
    XCTAssertEqual(buf[1], 0xAB);
    XCTAssertEqual(buf[2], 0xC0);

    // Aligned already: align and flush write nothing.
    XCTAssertEqual(writer.flush(), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 24u);
}

- (void)testWriterFullWidthValues
{
    unsigned char buf[16] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.write(true), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x7F), 7), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint32_t>(0x12345678u)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<int16_t>(-2)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint64_t>(0x0102030405060708ull)), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 120u);

    const unsigned char expected[15] = {0xFF, 0x12, 0x34, 0x56, 0x78, 0xFF, 0xFE,
                                        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    XCTAssertEqual(memcmp(buf, expected, sizeof(expected)), 0);
}

- (void)testWriterRejectsTooManyBitsAndIgnoresZeroBits
{
    char buf[8] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.write(static_cast<uint8_t>(0), 9), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0), 17), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(writer.write(static_cast<uint32_t>(0), 33), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xFF), 0), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 0u);
    XCTAssertTrue(writer.good());
}

- (void)testWriterOverflowFlushesPendingBitsAndReportsEof
{
    char buf[1] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x1), 3), CMNSTRM_OK); // 001
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0), 6), CMNSTRM_IO_EOF);
    XCTAssertEqual(buf[0], 0x20);
    XCTAssertEqual(writer.getBitCount(), 8u);
    XCTAssertFalse(writer.good());
    XCTAssertTrue(writer.eof());

    writer.reset();
    XCTAssertTrue(writer.good());
    XCTAssertEqual(writer.getBitCount(), 0u);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xC3)), CMNSTRM_OK);
    XCTAssertEqual(buf[0], static_cast<char>(0xC3));
}

- (void)testWriterSkipWritesZeroBits
{
    unsigned char buf[2];
    memset(buf, 0xFF, sizeof(buf));
    BufferBitWriter writer(buf, sizeof(buf));

    XCTAssertEqual(writer.skip(12), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xF), 4), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 16u);
    XCTAssertEqual(buf[0], 0x00);
    XCTAssertEqual(buf[1], 0x0F);
}

- (void)testWriterShrinkBufferAndIncrementBitCount
{
    char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0)), CMNSTRM_OK);

    XCTAssertEqual(writer.ShrinkBuffer(5), CMNSTRM_IO_FAIL); // larger than the 4-byte buffer
    writer.clear();
    XCTAssertEqual(writer.ShrinkBuffer(2), CMNSTRM_OK);
    XCTAssertEqual(writer.ShrinkBuffer(0), CMNSTRM_IO_FAIL); // below the 8 bits written
    writer.clear();

    XCTAssertEqual(writer.IncrementBitCount(4), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 12u);
    XCTAssertEqual(writer.IncrementBitCount(100), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 16u);
}

- (void)testWriterStateRoundTripKeepsPartialBits
{
    unsigned char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xA), 4), CMNSTRM_OK);
    BitStreamStateT<RawOStream> saved = writer.getState();

    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x5), 4), CMNSTRM_OK);
    XCTAssertEqual(buf[0], 0xA5);

    writer.setState(saved);
    XCTAssertEqual(writer.getBitCount(), 4u);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x3), 4), CMNSTRM_OK);
    XCTAssertEqual(buf[0], 0xA3);
    XCTAssertEqual(writer.getBitCount(), 8u);
}

- (void)testWriterByteArraysAlignedAndUnaligned
{
    unsigned char buf[8] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    const uint8_t bytes[2] = {0x12, 0x34};

    // Unaligned: the bytes follow the 4 bits already written.
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xF), 4), CMNSTRM_OK);
    XCTAssertEqual(writer.write(bytes, 2), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 20u);

    // writeAligned pads to the byte boundary first.
    const uint8_t one = 0x42;
    XCTAssertEqual(writer.writeAligned(&one, 1), CMNSTRM_OK);
    XCTAssertEqual(writer.getBitCount(), 32u);

    const unsigned char expected[4] = {0xF1, 0x23, 0x40, 0x42};
    XCTAssertEqual(memcmp(buf, expected, sizeof(expected)), 0);
}

- (void)testWriterCopyOwnsItsStorageAndKeepsPartialBits
{
    unsigned char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xA), 4), CMNSTRM_OK);

    BufferBitWriter copy(writer);
    if (copy.buffer() == nullptr) { XCTFail(@"copy has no buffer"); return; }
    XCTAssertTrue(copy.buffer() != reinterpret_cast<char *>(buf));
    XCTAssertEqual(copy.getBitCount(), 4u);
    XCTAssertEqual(copy.write(static_cast<uint8_t>(0x6), 4), CMNSTRM_OK);
    XCTAssertEqual(copy.buffer()[0], static_cast<char>(0xA6));
    XCTAssertEqual(buf[0], 0);
}

- (void)testWriterAssignment
{
    char source[2] = {0};
    BufferBitWriter writer(source, sizeof(source));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x9C)), CMNSTRM_OK);

    // Target without a stream: gets its own copy.
    BufferBitWriter fresh;
    fresh = writer;
    if (fresh.buffer() == nullptr) { XCTFail(@"no buffer"); return; }
    XCTAssertTrue(fresh.buffer() != source);
    XCTAssertEqual(fresh.getBitCount(), 8u);
    XCTAssertEqual(fresh.buffer()[0], static_cast<char>(0x9C));

    // Target with a large enough buffer: the content is copied into that buffer.
    char target[4] = {0};
    BufferBitWriter reused(target, sizeof(target));
    reused = writer;
    XCTAssertTrue(reused.buffer() == target);
    XCTAssertEqual(target[0], static_cast<char>(0x9C));
    XCTAssertEqual(reused.getBitCount(), 8u);

    BufferBitWriter &alias = reused;
    reused = alias;
    XCTAssertEqual(reused.getBitCount(), 8u);
}

- (void)testWriterAssignedFromAnEmptyWriterBecomesEmpty
{
    char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x3), 2), CMNSTRM_OK);

    BufferBitWriter empty;
    writer = empty;
    XCTAssertTrue(writer.buffer() == nullptr);
    XCTAssertEqual(writer.getBitCount(), 0u);

    // Usable again after a new Init.
    XCTAssertEqual(writer.Init(buf, sizeof(buf)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0x7E)), CMNSTRM_OK);
    XCTAssertEqual(buf[0], 0x7E);
}

- (void)testWriterDumpBufferAscii
{
    char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    XCTAssertEqual(writer.write(static_cast<uint16_t>(0xA1B2)), CMNSTRM_OK);
    XCTAssertEqual(writer.write(static_cast<uint8_t>(0xC), 4), CMNSTRM_OK);

    char *text = nullptr;
    size_t size = 0;
    FILE *out = open_memstream(&text, &size);
    if (out == nullptr) { XCTFail(@"open_memstream failed"); return; }
    writer.dump_buffer_ascii(out);
    fclose(out);

    // (20 bits + 7) / 8 = 3 bytes; the third one is still in the bit buffer, not in the stream.
    XCTAssertTrue(std::string("\na1 b2 00 \n") == std::string(text, size));
    free(text);

    BufferBitWriter empty;
    empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

- (void)testReaderRejectsMissingBufferOrLength
{
    const char buf[4] = {0};
    BufferBitReader reader;
    XCTAssertTrue(reader.buffer() == nullptr);
    XCTAssertEqual(reader.Init(static_cast<const char *>(nullptr), 4), CMNSTRM_PARAMS_BAD);
    XCTAssertEqual(reader.Init(buf, 0), CMNSTRM_PARAMS_BAD);
}

- (void)testReaderReadsBitFieldsPeeksAndAligns
{
    const unsigned char data[4] = {0xB9, 0xAB, 0xC0, 0x80};
    BufferBitReader reader(data, sizeof(data));
    if (reader.buffer() != reinterpret_cast<const char *>(data)) { XCTFail(@"buffer not used"); return; }

    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 3), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x5);
    XCTAssertEqual(reader.read(u8, 5), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x19);

    uint16_t u16 = 0;
    XCTAssertEqual(reader.peek(u16, 12), CMNSTRM_OK);
    XCTAssertEqual(u16, 0xABC);
    XCTAssertEqual(reader.getBitCount(), 8u);
    XCTAssertEqual(reader.read(u16, 12), CMNSTRM_OK);
    XCTAssertEqual(u16, 0xABC);
    XCTAssertEqual(reader.getBitCount(), 20u);

    XCTAssertEqual(reader.align(), CMNSTRM_OK);
    XCTAssertEqual(reader.getBitCount(), 24u);
    bool flag = false;
    XCTAssertEqual(reader.read(flag), CMNSTRM_OK);
    XCTAssertTrue(flag);
}

- (void)testReaderFullWidthValues
{
    const unsigned char data[15] = {0xFF, 0x12, 0x34, 0x56, 0x78, 0xFF, 0xFE,
                                    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    BufferBitReader reader(data, sizeof(data));

    uint8_t u8 = 0;
    uint32_t u32 = 0;
    int16_t i16 = 0;
    uint64_t u64 = 0;
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 0xFF);
    XCTAssertEqual(reader.read(u32), CMNSTRM_OK);
    XCTAssertEqual(u32, 0x12345678u);
    XCTAssertEqual(reader.read(i16), CMNSTRM_OK);
    XCTAssertEqual(i16, -2);
    XCTAssertEqual(reader.read(u64), CMNSTRM_OK);
    XCTAssertEqual(u64, 0x0102030405060708ull);
    XCTAssertEqual(reader.getBitCount(), 120u);
}

- (void)testReaderReportsEofPastTheEnd
{
    const char data[1] = {0x5A};
    BufferBitReader reader(data, sizeof(data));

    uint16_t u16 = 0;
    XCTAssertEqual(reader.read(u16, 12), CMNSTRM_IO_EOF);
    XCTAssertEqual(reader.getBitCount(), 0u);
    XCTAssertFalse(reader.good());

    reader.reset();
    XCTAssertTrue(reader.good());
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 8), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x5A);
}

- (void)testReaderByteArraysAlignedAndUnaligned
{
    const unsigned char data[4] = {0xF1, 0x23, 0x40, 0x42};
    BufferBitReader reader(data, sizeof(data));

    uint8_t nibble = 0;
    XCTAssertEqual(reader.read(nibble, 4), CMNSTRM_OK);
    XCTAssertEqual(nibble, 0xF);

    // Unaligned: each byte is assembled across the byte boundary.
    uint8_t bytes[2] = {0};
    XCTAssertEqual(reader.read(bytes, 2), CMNSTRM_OK);
    XCTAssertEqual(bytes[0], 0x12);
    XCTAssertEqual(bytes[1], 0x34);
    XCTAssertEqual(reader.read(bytes, 0), CMNSTRM_PARAMS_BAD);

    BufferBitReader aligned(data, sizeof(data));
    XCTAssertEqual(aligned.read(nibble, 3), CMNSTRM_OK);
    uint8_t one = 0;
    XCTAssertEqual(aligned.readAligned(&one, 1), CMNSTRM_OK);
    XCTAssertEqual(one, 0x23);
}

- (void)testReaderSkip
{
    const unsigned char data[2] = {0x00, 0x0F};
    BufferBitReader reader(data, sizeof(data));

    XCTAssertEqual(reader.skip(static_cast<BitCount_t>(12)), CMNSTRM_OK);
    XCTAssertEqual(reader.getBitCount(), 12u);
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 4), CMNSTRM_OK);
    XCTAssertEqual(u8, 0xF);

    BufferBitReader small(data, sizeof(data));
    XCTAssertEqual(small.skip(static_cast<uint8_t>(4)), CMNSTRM_OK);
    XCTAssertEqual(small.getBitCount(), 4u);
}

- (void)testReaderSkipAlignedAlignsThenSkipsWholeBytes
{
    const unsigned char data[4] = {0xA0, 0x11, 0x22, 0x33};
    BufferBitReader reader(data, sizeof(data));

    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 3), CMNSTRM_OK);
    XCTAssertEqual(reader.skipAligned(2), CMNSTRM_OK);
    XCTAssertEqual(reader.getBitCount(), 24u);
    XCTAssertEqual(reader.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x33);

    // Already aligned: only the bytes are skipped.
    BufferBitReader aligned(data, sizeof(data));
    XCTAssertEqual(aligned.skipAligned(1), CMNSTRM_OK);
    XCTAssertEqual(aligned.getBitCount(), 8u);
    XCTAssertEqual(aligned.read(u8), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x11);
}

- (void)testReaderCopyAndAssignmentKeepPartialBits
{
    const unsigned char data[2] = {0xB9, 0x00};
    BufferBitReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 3), CMNSTRM_OK);

    BufferBitReader copy(reader);
    if (copy.buffer() == nullptr) { XCTFail(@"copy has no buffer"); return; }
    XCTAssertTrue(copy.buffer() != reinterpret_cast<const char *>(data));
    XCTAssertEqual(copy.getBitCount(), 3u);
    XCTAssertEqual(copy.read(u8, 5), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x19);

    // Target without a stream: gets its own copy.
    BufferBitReader fresh;
    fresh = reader;
    if (fresh.buffer() == nullptr) { XCTFail(@"no buffer"); return; }
    XCTAssertEqual(fresh.getBitCount(), 3u);
    XCTAssertEqual(fresh.read(u8, 5), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x19);

    // Target with a smaller buffer: new storage of the source's size.
    const char tiny[1] = {0};
    BufferBitReader smaller(tiny, sizeof(tiny));
    smaller = reader;
    XCTAssertTrue(smaller.buffer() != tiny);
    XCTAssertEqual(smaller.read(u8, 5), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x19);

    BufferBitReader &alias = smaller;
    smaller = alias;
    XCTAssertEqual(smaller.getBitCount(), 8u);
}

- (void)testReaderAssignedFromAnEmptyReaderBecomesEmpty
{
    const char data[2] = {5, 6};
    BufferBitReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    XCTAssertEqual(reader.read(u8, 4), CMNSTRM_OK);

    BufferBitReader empty;
    reader = empty;
    XCTAssertTrue(reader.buffer() == nullptr);
    XCTAssertEqual(reader.getBitCount(), 0u);
}

// ---- std::ostream and std::istream specializations

- (void)testStdStreamsRoundTrip
{
    std::ostringstream out;
    {
        BitStreamWriterT<std::ostream> writer(out);
        XCTAssertEqual(writer.write(static_cast<uint8_t>(0x5), 3), CMNSTRM_OK);
        XCTAssertEqual(writer.write(static_cast<uint16_t>(0x1FFF), 13), CMNSTRM_OK);
        XCTAssertEqual(writer.write(static_cast<uint8_t>(0x1), 2), CMNSTRM_OK);
        XCTAssertEqual(writer.flush(), CMNSTRM_OK);
        XCTAssertEqual(writer.getBitCount(), 24u);
    }
    const std::string bytes = out.str();
    XCTAssertEqual(bytes.size(), 3u);
    if (bytes.size() < 3) { return; }
    XCTAssertEqual(static_cast<unsigned char>(bytes[0]), 0xBF);
    XCTAssertEqual(static_cast<unsigned char>(bytes[1]), 0xFF);
    XCTAssertEqual(static_cast<unsigned char>(bytes[2]), 0x40);

    std::istringstream in(bytes);
    BitStreamReaderT<std::istream> reader(in);
    uint8_t u8 = 0;
    uint16_t u16 = 0;
    XCTAssertEqual(reader.read(u8, 3), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x5);
    XCTAssertEqual(reader.read(u16, 13), CMNSTRM_OK);
    XCTAssertEqual(u16, 0x1FFF);
    XCTAssertEqual(reader.read(u8, 2), CMNSTRM_OK);
    XCTAssertEqual(u8, 0x1);
    XCTAssertEqual(reader.getBitCount(), 18u);
}

@end
