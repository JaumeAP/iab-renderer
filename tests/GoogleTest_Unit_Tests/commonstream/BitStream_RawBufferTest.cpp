// Unit tests for the memory-buffer and std::istream/std::ostream specializations of
// CommonStream::BitStreamReaderT and BitStreamWriterT (BitStreamReaderT.cpp, BitStreamWriterT.cpp).
// The file-stream specializations are covered by the other BitStream_* tests.
// Bits are packed most significant first.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "gtest/gtest.h"
#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef BitStreamWriterT<RawOStream> BufferBitWriter;
typedef BitStreamReaderT<RawIStream> BufferBitReader;

// ---- Writer on a memory buffer

TEST(BitStream_RawBufferTest, WriterRejectsMissingBufferOrLength)
{
    char buf[4];
    BufferBitWriter writer;
    EXPECT_TRUE(writer.buffer() == nullptr);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.Init(static_cast<char *>(nullptr), 4));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.Init(buf, 0));
}

TEST(BitStream_RawBufferTest, WriterPacksBitsMostSignificantFirst)
{
    unsigned char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_TRUE(writer.buffer() == reinterpret_cast<char *>(buf));

    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x5), 3));    // 101
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x19), 5));   // 11001
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0xABC), 12));
    EXPECT_EQ(20u, writer.getBitCount());

    // align pads the open byte with zero bits.
    EXPECT_EQ(CMNSTRM_OK, writer.align());
    EXPECT_EQ(24u, writer.getBitCount());
    EXPECT_EQ(0xB9, buf[0]);
    EXPECT_EQ(0xAB, buf[1]);
    EXPECT_EQ(0xC0, buf[2]);

    // Aligned already: align and flush write nothing.
    EXPECT_EQ(CMNSTRM_OK, writer.flush());
    EXPECT_EQ(24u, writer.getBitCount());
}

TEST(BitStream_RawBufferTest, WriterFullWidthValues)
{
    unsigned char buf[16] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    EXPECT_EQ(CMNSTRM_OK, writer.write(true));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x7F), 7));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint32_t>(0x12345678u)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<int16_t>(-2)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint64_t>(0x0102030405060708ull)));
    EXPECT_EQ(120u, writer.getBitCount());

    const unsigned char expected[15] = {0xFF, 0x12, 0x34, 0x56, 0x78, 0xFF, 0xFE,
                                        0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    EXPECT_EQ(0, memcmp(buf, expected, sizeof(expected)));
}

TEST(BitStream_RawBufferTest, WriterRejectsTooManyBitsAndIgnoresZeroBits)
{
    char buf[8] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.write(static_cast<uint8_t>(0), 9));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.write(static_cast<uint16_t>(0), 17));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.write(static_cast<uint32_t>(0), 33));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xFF), 0));
    EXPECT_EQ(0u, writer.getBitCount());
    EXPECT_TRUE(writer.good());
}

TEST(BitStream_RawBufferTest, WriterOverflowFlushesPendingBitsAndReportsEof)
{
    char buf[1] = {0};
    BufferBitWriter writer(buf, sizeof(buf));

    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x1), 3)); // 001
    EXPECT_EQ(CMNSTRM_IO_EOF, writer.write(static_cast<uint8_t>(0), 6));
    EXPECT_EQ(0x20, buf[0]);
    EXPECT_EQ(8u, writer.getBitCount());
    EXPECT_FALSE(writer.good());
    EXPECT_TRUE(writer.eof());

    writer.reset();
    EXPECT_TRUE(writer.good());
    EXPECT_EQ(0u, writer.getBitCount());
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xC3)));
    EXPECT_EQ(static_cast<char>(0xC3), buf[0]);
}

TEST(BitStream_RawBufferTest, WriterSkipWritesZeroBits)
{
    unsigned char buf[2];
    memset(buf, 0xFF, sizeof(buf));
    BufferBitWriter writer(buf, sizeof(buf));

    EXPECT_EQ(CMNSTRM_OK, writer.skip(12));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xF), 4));
    EXPECT_EQ(16u, writer.getBitCount());
    EXPECT_EQ(0x00, buf[0]);
    EXPECT_EQ(0x0F, buf[1]);
}

TEST(BitStream_RawBufferTest, WriterShrinkBufferAndIncrementBitCount)
{
    char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0)));

    EXPECT_EQ(CMNSTRM_IO_FAIL, writer.ShrinkBuffer(5)); // larger than the 4-byte buffer
    writer.clear();
    EXPECT_EQ(CMNSTRM_OK, writer.ShrinkBuffer(2));
    EXPECT_EQ(CMNSTRM_IO_FAIL, writer.ShrinkBuffer(0)); // below the 8 bits written
    writer.clear();

    EXPECT_EQ(CMNSTRM_OK, writer.IncrementBitCount(4));
    EXPECT_EQ(12u, writer.getBitCount());
    EXPECT_EQ(CMNSTRM_OK, writer.IncrementBitCount(100));
    EXPECT_EQ(16u, writer.getBitCount());
}

TEST(BitStream_RawBufferTest, WriterStateRoundTripKeepsPartialBits)
{
    unsigned char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xA), 4));
    BitStreamStateT<RawOStream> saved = writer.getState();

    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x5), 4));
    EXPECT_EQ(0xA5, buf[0]);

    writer.setState(saved);
    EXPECT_EQ(4u, writer.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x3), 4));
    EXPECT_EQ(0xA3, buf[0]);
    EXPECT_EQ(8u, writer.getBitCount());
}

TEST(BitStream_RawBufferTest, WriterByteArraysAlignedAndUnaligned)
{
    unsigned char buf[8] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    const uint8_t bytes[2] = {0x12, 0x34};

    // Unaligned: the bytes follow the 4 bits already written.
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xF), 4));
    EXPECT_EQ(CMNSTRM_OK, writer.write(bytes, 2));
    EXPECT_EQ(20u, writer.getBitCount());

    // writeAligned pads to the byte boundary first.
    const uint8_t one = 0x42;
    EXPECT_EQ(CMNSTRM_OK, writer.writeAligned(&one, 1));
    EXPECT_EQ(32u, writer.getBitCount());

    const unsigned char expected[4] = {0xF1, 0x23, 0x40, 0x42};
    EXPECT_EQ(0, memcmp(buf, expected, sizeof(expected)));
}

TEST(BitStream_RawBufferTest, WriterCopyOwnsItsStorageAndKeepsPartialBits)
{
    unsigned char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xA), 4));

    BufferBitWriter copy(writer);
    ASSERT_TRUE(copy.buffer() != nullptr);
    EXPECT_TRUE(copy.buffer() != reinterpret_cast<char *>(buf));
    EXPECT_EQ(4u, copy.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, copy.write(static_cast<uint8_t>(0x6), 4));
    EXPECT_EQ(static_cast<char>(0xA6), copy.buffer()[0]);
    EXPECT_EQ(0, buf[0]);
}

TEST(BitStream_RawBufferTest, WriterAssignment)
{
    char source[2] = {0};
    BufferBitWriter writer(source, sizeof(source));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x9C)));

    // Target without a stream: gets its own copy.
    BufferBitWriter fresh;
    fresh = writer;
    ASSERT_TRUE(fresh.buffer() != nullptr);
    EXPECT_TRUE(fresh.buffer() != source);
    EXPECT_EQ(8u, fresh.getBitCount());
    EXPECT_EQ(static_cast<char>(0x9C), fresh.buffer()[0]);

    // Target with a large enough buffer: the content is copied into that buffer.
    char target[4] = {0};
    BufferBitWriter reused(target, sizeof(target));
    reused = writer;
    EXPECT_TRUE(reused.buffer() == target);
    EXPECT_EQ(static_cast<char>(0x9C), target[0]);
    EXPECT_EQ(8u, reused.getBitCount());

    BufferBitWriter &alias = reused;
    reused = alias;
    EXPECT_EQ(8u, reused.getBitCount());
}

TEST(BitStream_RawBufferTest, WriterAssignedFromAnEmptyWriterBecomesEmpty)
{
    char buf[2] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x3), 2));

    BufferBitWriter empty;
    writer = empty;
    EXPECT_TRUE(writer.buffer() == nullptr);
    EXPECT_EQ(0u, writer.getBitCount());

    // Usable again after a new Init.
    EXPECT_EQ(CMNSTRM_OK, writer.Init(buf, sizeof(buf)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x7E)));
    EXPECT_EQ(0x7E, buf[0]);
}

TEST(BitStream_RawBufferTest, WriterDumpBufferAscii)
{
    char buf[4] = {0};
    BufferBitWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0xA1B2)));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xC), 4));

    char *text = nullptr;
    size_t size = 0;
    FILE *out = open_memstream(&text, &size);
    ASSERT_TRUE(out != nullptr);
    writer.dump_buffer_ascii(out);
    fclose(out);

    // (20 bits + 7) / 8 = 3 bytes; the third one is still in the bit buffer, not in the stream.
    EXPECT_EQ(std::string("\na1 b2 00 \n"), std::string(text, size));
    free(text);

    BufferBitWriter empty;
    empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

TEST(BitStream_RawBufferTest, ReaderRejectsMissingBufferOrLength)
{
    const char buf[4] = {0};
    BufferBitReader reader;
    EXPECT_TRUE(reader.buffer() == nullptr);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.Init(static_cast<const char *>(nullptr), 4));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.Init(buf, 0));
}

TEST(BitStream_RawBufferTest, ReaderReadsBitFieldsPeeksAndAligns)
{
    const unsigned char data[4] = {0xB9, 0xAB, 0xC0, 0x80};
    BufferBitReader reader(data, sizeof(data));
    ASSERT_TRUE(reader.buffer() == reinterpret_cast<const char *>(data));

    uint8_t u8 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 3));
    EXPECT_EQ(0x5, u8);
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 5));
    EXPECT_EQ(0x19, u8);

    uint16_t u16 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.peek(u16, 12));
    EXPECT_EQ(0xABC, u16);
    EXPECT_EQ(8u, reader.getBitCount());
    EXPECT_EQ(CMNSTRM_OK, reader.read(u16, 12));
    EXPECT_EQ(0xABC, u16);
    EXPECT_EQ(20u, reader.getBitCount());

    EXPECT_EQ(CMNSTRM_OK, reader.align());
    EXPECT_EQ(24u, reader.getBitCount());
    bool flag = false;
    EXPECT_EQ(CMNSTRM_OK, reader.read(flag));
    EXPECT_TRUE(flag);
}

TEST(BitStream_RawBufferTest, ReaderFullWidthValues)
{
    const unsigned char data[15] = {0xFF, 0x12, 0x34, 0x56, 0x78, 0xFF, 0xFE,
                                    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    BufferBitReader reader(data, sizeof(data));

    uint8_t u8 = 0;
    uint32_t u32 = 0;
    int16_t i16 = 0;
    uint64_t u64 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(0xFF, u8);
    EXPECT_EQ(CMNSTRM_OK, reader.read(u32));
    EXPECT_EQ(0x12345678u, u32);
    EXPECT_EQ(CMNSTRM_OK, reader.read(i16));
    EXPECT_EQ(-2, i16);
    EXPECT_EQ(CMNSTRM_OK, reader.read(u64));
    EXPECT_EQ(0x0102030405060708ull, u64);
    EXPECT_EQ(120u, reader.getBitCount());
}

TEST(BitStream_RawBufferTest, ReaderReportsEofPastTheEnd)
{
    const char data[1] = {0x5A};
    BufferBitReader reader(data, sizeof(data));

    uint16_t u16 = 0;
    EXPECT_EQ(CMNSTRM_IO_EOF, reader.read(u16, 12));
    EXPECT_EQ(0u, reader.getBitCount());
    EXPECT_FALSE(reader.good());

    reader.reset();
    EXPECT_TRUE(reader.good());
    uint8_t u8 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 8));
    EXPECT_EQ(0x5A, u8);
}

TEST(BitStream_RawBufferTest, ReaderByteArraysAlignedAndUnaligned)
{
    const unsigned char data[4] = {0xF1, 0x23, 0x40, 0x42};
    BufferBitReader reader(data, sizeof(data));

    uint8_t nibble = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(nibble, 4));
    EXPECT_EQ(0xF, nibble);

    // Unaligned: each byte is assembled across the byte boundary.
    uint8_t bytes[2] = {0};
    EXPECT_EQ(CMNSTRM_OK, reader.read(bytes, 2));
    EXPECT_EQ(0x12, bytes[0]);
    EXPECT_EQ(0x34, bytes[1]);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.read(bytes, 0));

    BufferBitReader aligned(data, sizeof(data));
    ASSERT_EQ(CMNSTRM_OK, aligned.read(nibble, 3));
    uint8_t one = 0;
    EXPECT_EQ(CMNSTRM_OK, aligned.readAligned(&one, 1));
    EXPECT_EQ(0x23, one);
}

TEST(BitStream_RawBufferTest, ReaderSkip)
{
    const unsigned char data[2] = {0x00, 0x0F};
    BufferBitReader reader(data, sizeof(data));

    EXPECT_EQ(CMNSTRM_OK, reader.skip(static_cast<BitCount_t>(12)));
    EXPECT_EQ(12u, reader.getBitCount());
    uint8_t u8 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 4));
    EXPECT_EQ(0xF, u8);

    BufferBitReader small(data, sizeof(data));
    EXPECT_EQ(CMNSTRM_OK, small.skip(static_cast<uint8_t>(4)));
    EXPECT_EQ(4u, small.getBitCount());
}

TEST(BitStream_RawBufferTest, ReaderCopyAndAssignmentKeepPartialBits)
{
    const unsigned char data[2] = {0xB9, 0x00};
    BufferBitReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8, 3));

    BufferBitReader copy(reader);
    ASSERT_TRUE(copy.buffer() != nullptr);
    EXPECT_TRUE(copy.buffer() != reinterpret_cast<const char *>(data));
    EXPECT_EQ(3u, copy.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, copy.read(u8, 5));
    EXPECT_EQ(0x19, u8);

    // Target without a stream: gets its own copy.
    BufferBitReader fresh;
    fresh = reader;
    ASSERT_TRUE(fresh.buffer() != nullptr);
    EXPECT_EQ(3u, fresh.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, fresh.read(u8, 5));
    EXPECT_EQ(0x19, u8);

    // Target with a smaller buffer: new storage of the source's size.
    const char tiny[1] = {0};
    BufferBitReader smaller(tiny, sizeof(tiny));
    smaller = reader;
    EXPECT_TRUE(smaller.buffer() != tiny);
    ASSERT_EQ(CMNSTRM_OK, smaller.read(u8, 5));
    EXPECT_EQ(0x19, u8);

    BufferBitReader &alias = smaller;
    smaller = alias;
    EXPECT_EQ(8u, smaller.getBitCount());
}

TEST(BitStream_RawBufferTest, ReaderSkipAlignedAlignsThenSkipsWholeBytes)
{
    const unsigned char data[4] = {0xA0, 0x11, 0x22, 0x33};
    BufferBitReader reader(data, sizeof(data));

    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8, 3));
    EXPECT_EQ(CMNSTRM_OK, reader.skipAligned(2));
    EXPECT_EQ(24u, reader.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(0x33, u8);

    // Already aligned: only the bytes are skipped.
    BufferBitReader aligned(data, sizeof(data));
    EXPECT_EQ(CMNSTRM_OK, aligned.skipAligned(1));
    EXPECT_EQ(8u, aligned.getBitCount());
    ASSERT_EQ(CMNSTRM_OK, aligned.read(u8));
    EXPECT_EQ(0x11, u8);
}

TEST(BitStream_RawBufferTest, ReaderAssignedFromAnEmptyReaderBecomesEmpty)
{
    const char data[2] = {5, 6};
    BufferBitReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8, 4));

    BufferBitReader empty;
    reader = empty;
    EXPECT_TRUE(reader.buffer() == nullptr);
    EXPECT_EQ(0u, reader.getBitCount());
}

// ---- std::ostream and std::istream specializations

TEST(BitStream_RawBufferTest, StdStreamsRoundTrip)
{
    std::ostringstream out;
    {
        BitStreamWriterT<std::ostream> writer(out);
        EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x5), 3));
        EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0x1FFF), 13));
        EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x1), 2));
        EXPECT_EQ(CMNSTRM_OK, writer.flush());
        EXPECT_EQ(24u, writer.getBitCount());
    }
    const std::string bytes = out.str();
    ASSERT_EQ(3u, bytes.size());
    EXPECT_EQ(static_cast<char>(0xBF), bytes[0]);
    EXPECT_EQ(static_cast<char>(0xFF), bytes[1]);
    EXPECT_EQ(static_cast<char>(0x40), bytes[2]);

    std::istringstream in(bytes);
    BitStreamReaderT<std::istream> reader(in);
    uint8_t u8 = 0;
    uint16_t u16 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 3));
    EXPECT_EQ(0x5, u8);
    EXPECT_EQ(CMNSTRM_OK, reader.read(u16, 13));
    EXPECT_EQ(0x1FFF, u16);
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8, 2));
    EXPECT_EQ(0x1, u8);
    EXPECT_EQ(18u, reader.getBitCount());
}
