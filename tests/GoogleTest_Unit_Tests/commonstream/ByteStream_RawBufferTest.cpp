// Unit tests for the memory-buffer and std::istream/std::ostream specializations of
// CommonStream::ByteStreamReaderT and ByteStreamWriterT (ByteStreamReaderT.cpp, ByteStreamWriterT.cpp).
// The file-stream specializations are covered by the other ByteStream_* tests.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "gtest/gtest.h"
#include "commonstream/bytestream/ByteStreamReaderT.h"
#include "commonstream/bytestream/ByteStreamWriterT.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

typedef ByteStreamWriterT<RawOStream> BufferWriter;
typedef ByteStreamReaderT<RawIStream> BufferReader;

// ---- Writer on a memory buffer

TEST(ByteStream_RawBufferTest, WriterRejectsMissingBufferOrLength)
{
    char buf[4];
    BufferWriter writer;
    EXPECT_TRUE(writer.buffer() == nullptr);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.Init(static_cast<char *>(nullptr), 4));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, writer.Init(buf, 0));
}

TEST(ByteStream_RawBufferTest, WriterWritesBigEndianValues)
{
    unsigned char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    ASSERT_TRUE(writer.buffer() == reinterpret_cast<char *>(buf));

    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xA1)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0x1234)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint32_t>(0x56789ABCu)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(true));
    const uint8_t raw[2] = {0xEE, 0xFF};
    EXPECT_EQ(CMNSTRM_OK, writer.write(raw, 2));
    EXPECT_EQ(10u, writer.getByteCount());

    const unsigned char expected[10] = {0xA1, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0x01, 0xEE, 0xFF};
    EXPECT_EQ(0, memcmp(buf, expected, sizeof(expected)));
    EXPECT_TRUE(writer.good());
}

TEST(ByteStream_RawBufferTest, WriterReportsEofWhenTheBufferIsFull)
{
    char buf[3] = {0};
    BufferWriter writer(buf, sizeof(buf));

    EXPECT_EQ(CMNSTRM_IO_EOF, writer.write(static_cast<uint32_t>(0x01020304u)));
    EXPECT_EQ(0u, writer.getByteCount());
    EXPECT_FALSE(writer.good());
    EXPECT_TRUE(writer.eof());

    // reset() clears the error and goes back to the start.
    writer.reset();
    EXPECT_TRUE(writer.good());
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0x0A0B)));
    EXPECT_EQ(2u, writer.getByteCount());
    EXPECT_EQ(0x0A, buf[0]);
    EXPECT_EQ(0x0B, buf[1]);
}

TEST(ByteStream_RawBufferTest, WriterSkipAndSeek)
{
    unsigned char buf[6];
    memset(buf, 0x55, sizeof(buf));
    BufferWriter writer(buf, sizeof(buf));

    EXPECT_EQ(CMNSTRM_OK, writer.skip(3));
    EXPECT_EQ(3u, writer.getByteCount());
    EXPECT_EQ(0, buf[0]);
    EXPECT_EQ(0, buf[2]);
    EXPECT_EQ(0x55, buf[3]);

    EXPECT_EQ(CMNSTRM_OK, writer.seek(1));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x77)));
    EXPECT_EQ(0x77, buf[1]);
}

TEST(ByteStream_RawBufferTest, WriterShrinkBufferAndIncrementByteCount)
{
    char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint32_t>(0)));

    // The limit is kept as CHAR_BIT times the buffer length (ByteStreamWriterT.cpp, Init).
    EXPECT_EQ(CMNSTRM_IO_FAIL, writer.ShrinkBuffer(17));
    writer.clear();
    EXPECT_EQ(CMNSTRM_OK, writer.ShrinkBuffer(8));
    EXPECT_EQ(CMNSTRM_IO_FAIL, writer.ShrinkBuffer(0));
    writer.clear();

    EXPECT_EQ(CMNSTRM_OK, writer.IncrementByteCount(10));
    EXPECT_EQ(14u, writer.getByteCount());
    EXPECT_EQ(CMNSTRM_OK, writer.IncrementByteCount(1000));
    EXPECT_EQ(static_cast<ByteCount_t>(8 * CHAR_BIT), writer.getByteCount());
}

TEST(ByteStream_RawBufferTest, WriterSeekBackOverwritesAndKeepsCounting)
{
    char buf[8] = {0};
    BufferWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0x0102)));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint32_t>(0x03040506u)));
    EXPECT_EQ(6u, writer.getByteCount());

    // seek moves the write position only; the byte count keeps growing.
    EXPECT_EQ(CMNSTRM_OK, writer.seek(2));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x99)));
    EXPECT_EQ(static_cast<char>(0x99), buf[2]);
    EXPECT_EQ(0x04, buf[3]);
    EXPECT_EQ(7u, writer.getByteCount());
}

TEST(ByteStream_RawBufferTest, WriterCopyOwnsItsStorage)
{
    char buf[4] = {0};
    BufferWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0x11)));

    BufferWriter copy(writer);
    ASSERT_TRUE(copy.buffer() != nullptr);
    EXPECT_TRUE(copy.buffer() != buf);
    EXPECT_EQ(1u, copy.getByteCount());
    EXPECT_EQ(CMNSTRM_OK, copy.write(static_cast<uint8_t>(0x22)));
    EXPECT_EQ(0x22, copy.buffer()[1]);
    EXPECT_EQ(0, buf[1]);
}

TEST(ByteStream_RawBufferTest, WriterAssignment)
{
    char source[4] = {0};
    BufferWriter writer(source, sizeof(source));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0x3344)));

    // Target without a stream: gets its own copy.
    BufferWriter fresh;
    fresh = writer;
    ASSERT_TRUE(fresh.buffer() != nullptr);
    EXPECT_TRUE(fresh.buffer() != source);
    EXPECT_EQ(2u, fresh.getByteCount());
    EXPECT_EQ(0x33, fresh.buffer()[0]);

    // Target with a large enough buffer: the content is copied into that buffer.
    char target[8] = {0};
    BufferWriter reused(target, sizeof(target));
    reused = writer;
    EXPECT_TRUE(reused.buffer() == target);
    EXPECT_EQ(0x33, target[0]);
    EXPECT_EQ(0x44, target[1]);
    EXPECT_EQ(2u, reused.getByteCount());

    BufferWriter &alias = reused;
    reused = alias;
    EXPECT_EQ(2u, reused.getByteCount());
}

TEST(ByteStream_RawBufferTest, WriterAssignedFromAnEmptyWriterBecomesEmpty)
{
    char buf[4] = {0};
    BufferWriter writer(buf, sizeof(buf));
    ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(1)));

    BufferWriter empty;
    writer = empty;
    EXPECT_TRUE(writer.buffer() == nullptr);
    EXPECT_EQ(0u, writer.getByteCount());

    // Usable again after a new Init.
    EXPECT_EQ(CMNSTRM_OK, writer.Init(buf, sizeof(buf)));
    EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(2)));
    EXPECT_EQ(2, buf[0]);
}

TEST(ByteStream_RawBufferTest, WriterDumpBufferAscii)
{
    char buf[16] = {0};
    BufferWriter writer(buf, sizeof(buf));
    for (uint8_t i = 0; i < 16; i++)
    {
        ASSERT_EQ(CMNSTRM_OK, writer.write(static_cast<uint8_t>(0xF0 + i)));
    }

    char *text = nullptr;
    size_t size = 0;
    FILE *out = open_memstream(&text, &size);
    ASSERT_TRUE(out != nullptr);
    writer.dump_buffer_ascii(out);
    fclose(out);

    // It prints (byteCount + 7) / 8 bytes: 2 of the 16 written.
    EXPECT_EQ(std::string("\nf0 f1 \n"), std::string(text, size));
    free(text);

    BufferWriter empty;
    empty.dump_buffer_ascii(stdout); // no stream: prints nothing
}

// ---- Reader on a memory buffer

TEST(ByteStream_RawBufferTest, ReaderRejectsMissingBufferOrLength)
{
    const char buf[4] = {0};
    BufferReader reader;
    EXPECT_TRUE(reader.buffer() == nullptr);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.Init(static_cast<const char *>(nullptr), 4));
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.Init(buf, 0));
}

TEST(ByteStream_RawBufferTest, ReaderReadsBigEndianValuesAndPeeks)
{
    const unsigned char data[9] = {0x12, 0x34, 0xAB, 0x01, 0x02, 0x03, 0x04, 0x01, 0x7F};
    BufferReader reader(data, sizeof(data));
    ASSERT_TRUE(reader.buffer() == reinterpret_cast<const char *>(data));

    uint16_t u16 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.peek(u16));
    EXPECT_EQ(0x1234, u16);
    EXPECT_EQ(0u, reader.getByteCount());
    EXPECT_EQ(0u, reader.getPosition());

    EXPECT_EQ(CMNSTRM_OK, reader.read(u16));
    EXPECT_EQ(0x1234, u16);
    uint8_t u8 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(0xAB, u8);
    uint32_t u32 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u32));
    EXPECT_EQ(0x01020304u, u32);
    bool flag = false;
    EXPECT_EQ(CMNSTRM_OK, reader.read(flag));
    EXPECT_TRUE(flag);
    EXPECT_EQ(8u, reader.getByteCount());
    EXPECT_EQ(8u, reader.getPosition());
}

TEST(ByteStream_RawBufferTest, ReaderReportsEofPastTheEnd)
{
    const char data[3] = {1, 2, 3};
    BufferReader reader(data, sizeof(data));

    uint32_t u32 = 0;
    EXPECT_EQ(CMNSTRM_IO_EOF, reader.read(u32));
    EXPECT_EQ(0u, reader.getByteCount());
    EXPECT_FALSE(reader.good());

    reader.reset();
    EXPECT_TRUE(reader.good());
    uint8_t bytes[3] = {0};
    EXPECT_EQ(CMNSTRM_OK, reader.read(bytes, 3));
    EXPECT_EQ(3, bytes[2]);
    EXPECT_EQ(CMNSTRM_PARAMS_BAD, reader.read(bytes, 0));
}

TEST(ByteStream_RawBufferTest, ReaderSkipAndSeek)
{
    const char data[6] = {10, 20, 30, 40, 50, 60};
    BufferReader reader(data, sizeof(data));

    EXPECT_EQ(CMNSTRM_OK, reader.skip(2));
    EXPECT_EQ(2u, reader.getByteCount());

    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(30, u8);

    // seek moves the read position only; the byte count keeps growing.
    EXPECT_EQ(CMNSTRM_OK, reader.seek(2));
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(30, u8);
    EXPECT_EQ(4u, reader.getByteCount());

    EXPECT_EQ(CMNSTRM_OK, reader.seek(5));
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));
    EXPECT_EQ(60, u8);
}

TEST(ByteStream_RawBufferTest, ReaderCopyAndAssignment)
{
    const char data[4] = {1, 2, 3, 4};
    BufferReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));

    BufferReader copy(reader);
    ASSERT_TRUE(copy.buffer() != nullptr);
    EXPECT_TRUE(copy.buffer() != data);
    EXPECT_EQ(1u, copy.getByteCount());
    ASSERT_EQ(CMNSTRM_OK, copy.read(u8));
    EXPECT_EQ(2, u8);

    // Target without a stream: gets its own copy.
    BufferReader fresh;
    fresh = reader;
    ASSERT_TRUE(fresh.buffer() != nullptr);
    EXPECT_EQ(1u, fresh.getByteCount());
    ASSERT_EQ(CMNSTRM_OK, fresh.read(u8));
    EXPECT_EQ(2, u8);

    // Target with a smaller buffer: new storage of the source's size.
    const char small[2] = {9, 9};
    BufferReader smaller(small, sizeof(small));
    smaller = reader;
    EXPECT_TRUE(smaller.buffer() != small);
    ASSERT_EQ(CMNSTRM_OK, smaller.read(u8));
    EXPECT_EQ(2, u8);

    BufferReader &alias = smaller;
    smaller = alias;
    EXPECT_EQ(2u, smaller.getByteCount());
}

TEST(ByteStream_RawBufferTest, ReaderAssignedFromAnEmptyReaderBecomesEmpty)
{
    const char data[2] = {5, 6};
    BufferReader reader(data, sizeof(data));
    uint8_t u8 = 0;
    ASSERT_EQ(CMNSTRM_OK, reader.read(u8));

    BufferReader empty;
    reader = empty;
    EXPECT_TRUE(reader.buffer() == nullptr);
    EXPECT_EQ(0u, reader.getByteCount());
}

// ---- std::ostream and std::istream specializations

TEST(ByteStream_RawBufferTest, StdStreamsRoundTrip)
{
    std::ostringstream out;
    {
        ByteStreamWriterT<std::ostream> writer(out);
        EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<uint16_t>(0xBEEF)));
        EXPECT_EQ(CMNSTRM_OK, writer.write(static_cast<int32_t>(-2)));
        EXPECT_EQ(6u, writer.getByteCount());
    }
    const std::string bytes = out.str();
    ASSERT_EQ(6u, bytes.size());
    EXPECT_EQ(static_cast<char>(0xBE), bytes[0]);
    EXPECT_EQ(static_cast<char>(0xEF), bytes[1]);

    std::istringstream in(bytes);
    ByteStreamReaderT<std::istream> reader(in);
    uint16_t u16 = 0;
    int32_t i32 = 0;
    EXPECT_EQ(CMNSTRM_OK, reader.read(u16));
    EXPECT_EQ(0xBEEF, u16);
    EXPECT_EQ(CMNSTRM_OK, reader.read(i32));
    EXPECT_EQ(-2, i32);
    EXPECT_EQ(6u, reader.getByteCount());
}
