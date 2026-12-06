// Unit tests for CommonStream::RawStream, RawIStream and RawOStream
// (src/lib/commonstream/rawstream): memory-buffer streams used by the
// ByteStream reader and writer specializations.

#include <cstring>

#include "gtest/gtest.h"
#include "commonstream/rawstream/RawStream.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

// RawStream keeps its own state encoding (RawStream.h): bad 1, fail 2, eof 4.
// These are not libc++'s std::ios_base values (eofbit 2, failbit 4), so the tests use RawStream's.
static const std::ios_base::iostate kRawBad = static_cast<std::ios_base::iostate>(1);
static const std::ios_base::iostate kRawFail = static_cast<std::ios_base::iostate>(2);
static const std::ios_base::iostate kRawEof = static_cast<std::ios_base::iostate>(4);

TEST(RawStream_Test, DefaultConstructedIsEmptyAndGood)
{
    RawStream s;
    EXPECT_TRUE(s.buffer() == nullptr);
    EXPECT_EQ(0u, s.buffer_size());
    EXPECT_EQ(0u, s.tell());
    EXPECT_EQ(0u, s.gcount());
    EXPECT_TRUE(s.good());
    EXPECT_FALSE(s.fail());
    EXPECT_FALSE(s.eof());
    EXPECT_FALSE(s.bad());
}

TEST(RawStream_Test, ExternalBufferIsUsedWithoutCopy)
{
    char buf[8] = {0};
    const char cbuf[4] = {1, 2, 3, 4};

    RawStream s(buf, 8);
    EXPECT_TRUE(s.buffer() == buf);
    EXPECT_EQ(8u, s.buffer_size());

    RawStream cs(cbuf, 4);
    EXPECT_TRUE(cs.buffer() == cbuf);
    EXPECT_EQ(4u, cs.buffer_size());

    // Dealloc leaves a buffer the stream does not own untouched.
    s.Dealloc();
    EXPECT_TRUE(s.buffer() == buf);
    EXPECT_EQ(8u, s.buffer_size());
}

TEST(RawStream_Test, OwnStorageIsAllocatedAndReleased)
{
    RawStream s(16);
    ASSERT_TRUE(s.buffer() != nullptr);
    EXPECT_EQ(16u, s.buffer_size());
    EXPECT_TRUE(s.good());

    s.Dealloc();
    EXPECT_TRUE(s.buffer() == nullptr);
    EXPECT_EQ(0u, s.buffer_size());

    // Init(size) on a stream that owns storage replaces it.
    EXPECT_EQ(CMNSTRM_OK, s.Init(static_cast<BitCount_t>(4)));
    ASSERT_TRUE(s.buffer() != nullptr);
    EXPECT_EQ(4u, s.buffer_size());
    EXPECT_EQ(CMNSTRM_OK, s.Init(static_cast<BitCount_t>(32)));
    EXPECT_EQ(32u, s.buffer_size());
}

TEST(RawStream_Test, CopyConstructorMakesAnIndependentCopy)
{
    char buf[4] = {10, 20, 30, 40};
    RawStream a(buf, 4);
    ASSERT_EQ(CMNSTRM_OK, a.seek(static_cast<BitCount_t>(2)));
    a.setstate(kRawEof);

    RawStream b(a);
    ASSERT_TRUE(b.buffer() != nullptr);
    EXPECT_TRUE(b.buffer() != buf);
    EXPECT_EQ(4u, b.buffer_size());
    EXPECT_EQ(0, memcmp(b.buffer(), buf, 4));
    EXPECT_EQ(2u, b.tell());
    EXPECT_TRUE(b.eof());

    b.buffer()[0] = 99;
    EXPECT_EQ(10, buf[0]);
}

TEST(RawStream_Test, InitReuseKeepsALargeEnoughBuffer)
{
    char src[4] = {1, 2, 3, 4};
    RawStream source(src, 4);

    RawStream big(16);
    char *bigStorage = big.buffer();
    EXPECT_EQ(CMNSTRM_OK, big.InitReuse(source));
    EXPECT_TRUE(big.buffer() == bigStorage);
    EXPECT_EQ(4u, big.buffer_size());
    EXPECT_EQ(0, memcmp(big.buffer(), src, 4));

    // Too small: new storage of the source's size (the allocator may hand back the same address).
    RawStream small(2);
    EXPECT_EQ(CMNSTRM_OK, small.InitReuse(source));
    ASSERT_TRUE(small.buffer() != nullptr);
    EXPECT_TRUE(small.buffer() != src);
    EXPECT_EQ(4u, small.buffer_size());
    EXPECT_EQ(0, memcmp(small.buffer(), src, 4));
}

TEST(RawStream_Test, AssignmentCopiesAndSelfAssignmentIsANoOp)
{
    char src[3] = {7, 8, 9};
    RawStream source(src, 3);
    ASSERT_EQ(CMNSTRM_OK, source.seek(static_cast<BitCount_t>(1)));

    RawStream target;
    target = source;
    ASSERT_TRUE(target.buffer() != nullptr);
    EXPECT_EQ(3u, target.buffer_size());
    EXPECT_EQ(1u, target.tell());
    EXPECT_EQ(0, memcmp(target.buffer(), src, 3));

    char *before = target.buffer();
    RawStream &alias = target;
    target = alias;
    EXPECT_TRUE(target.buffer() == before);
    EXPECT_EQ(3u, target.buffer_size());
}

TEST(RawStream_Test, StateBits)
{
    RawStream s;
    s.setstate(kRawEof);
    EXPECT_TRUE(s.eof());
    EXPECT_FALSE(s.fail());
    EXPECT_FALSE(s.good());
    EXPECT_EQ(kRawEof, s.rdstate());

    s.setstate(kRawFail);
    EXPECT_TRUE(s.fail());
    EXPECT_FALSE(s.eof());

    s.setstate(kRawBad);
    EXPECT_TRUE(s.bad());
    EXPECT_FALSE(s.fail());

    s.clear();
    EXPECT_TRUE(s.good());
    EXPECT_EQ(static_cast<std::ios_base::iostate>(0), s.rdstate());

    // A bit outside eof, fail and bad sets bad and fail.
    s.setstate(static_cast<std::ios_base::iostate>(8));
    EXPECT_TRUE(s.bad());
    EXPECT_TRUE(s.fail());
}

TEST(RawStream_Test, SeekToAbsolutePosition)
{
    char buf[8] = {0};
    RawStream s(buf, 8);

    EXPECT_EQ(CMNSTRM_OK, s.seek(static_cast<BitCount_t>(8)));
    EXPECT_EQ(8u, s.tell());
    EXPECT_TRUE(s.good());

    EXPECT_EQ(CMNSTRM_IO_FAIL, s.seek(static_cast<BitCount_t>(9)));
    EXPECT_EQ(8u, s.tell());
    EXPECT_TRUE(s.fail());
}

TEST(RawStream_Test, SeekRelativeToBeginCurrentAndEnd)
{
    char buf[8] = {0};
    RawStream s(buf, 8);

    EXPECT_EQ(CMNSTRM_OK, s.seek(static_cast<SBitCount_t>(3), std::ios_base::beg));
    EXPECT_EQ(3u, s.tell());
    EXPECT_EQ(CMNSTRM_OK, s.seek(static_cast<SBitCount_t>(2), std::ios_base::cur));
    EXPECT_EQ(5u, s.tell());
    EXPECT_EQ(CMNSTRM_OK, s.seek(static_cast<SBitCount_t>(-1), std::ios_base::end));
    EXPECT_EQ(7u, s.tell());
    EXPECT_TRUE(s.good());

    EXPECT_EQ(CMNSTRM_IO_FAIL, s.seek(static_cast<SBitCount_t>(-8), std::ios_base::cur));
    EXPECT_TRUE(s.fail());
    EXPECT_EQ(7u, s.tell());

    s.clear();
    EXPECT_EQ(CMNSTRM_IO_FAIL, s.seek(static_cast<SBitCount_t>(1), std::ios_base::end));
    EXPECT_TRUE(s.fail());
}

TEST(RawIStream_Test, ReadGetAndEndOfBuffer)
{
    const char data[5] = {'a', 'b', 'c', 'd', 'e'};
    RawIStream in(data, 5);

    char out[4] = {0};
    EXPECT_EQ(CMNSTRM_OK, in.read(out, 3));
    EXPECT_EQ(0, memcmp(out, "abc", 3));
    EXPECT_EQ(3u, in.gcount());
    EXPECT_EQ(3u, in.tellg());

    char c = 0;
    EXPECT_EQ(CMNSTRM_OK, in.get(c));
    EXPECT_EQ('d', c);
    EXPECT_EQ(1u, in.gcount());

    // Asking for more than is left copies the rest and reports EOF.
    memset(out, 0, sizeof(out));
    EXPECT_EQ(CMNSTRM_IO_EOF, in.read(out, 4));
    EXPECT_EQ('e', out[0]);
    EXPECT_EQ(1u, in.gcount());
    EXPECT_EQ(5u, in.tellg());
    EXPECT_TRUE(in.eof());

    EXPECT_EQ(CMNSTRM_IO_EOF, in.get(c));
}

TEST(RawIStream_Test, SeekgAbsoluteAndRelative)
{
    const char data[4] = {1, 2, 3, 4};
    RawIStream in(data, 4);

    EXPECT_EQ(CMNSTRM_OK, in.seekg(IABStreamPos(2)));
    char c = 0;
    ASSERT_EQ(CMNSTRM_OK, in.get(c));
    EXPECT_EQ(3, c);

    EXPECT_EQ(CMNSTRM_OK, in.seekg(IABStreamOff(-4), std::ios_base::end));
    ASSERT_EQ(CMNSTRM_OK, in.get(c));
    EXPECT_EQ(1, c);

    EXPECT_EQ(CMNSTRM_IO_FAIL, in.seekg(IABStreamPos(5)));
    EXPECT_TRUE(in.fail());
}

TEST(RawIStream_Test, OwnStorageCopyAndAssignment)
{
    RawIStream empty;
    EXPECT_TRUE(empty.buffer() == nullptr);

    RawIStream owned(static_cast<BitCount_t>(6));
    ASSERT_TRUE(owned.buffer() != nullptr);
    memcpy(owned.buffer(), "xyzuvw", 6);

    RawIStream copy(owned);
    EXPECT_TRUE(copy.buffer() != owned.buffer());
    char out[6] = {0};
    EXPECT_EQ(CMNSTRM_OK, copy.read(out, 6));
    EXPECT_EQ(0, memcmp(out, "xyzuvw", 6));

    RawIStream assigned;
    assigned = owned;
    EXPECT_EQ(6u, assigned.buffer_size());
    EXPECT_EQ(0, memcmp(assigned.buffer(), "xyzuvw", 6));
}

TEST(RawOStream_Test, WriteAndOverflow)
{
    char buf[4] = {0};
    RawOStream out(buf, 4);

    EXPECT_EQ(CMNSTRM_OK, out.write("ab", 2));
    EXPECT_EQ(2u, out.gcount());
    EXPECT_EQ(2u, out.tellp());

    // Writing past the end copies what fits and reports EOF.
    EXPECT_EQ(CMNSTRM_IO_EOF, out.write("cdef", 4));
    EXPECT_EQ(2u, out.gcount());
    EXPECT_EQ(4u, out.tellp());
    EXPECT_TRUE(out.eof());
    EXPECT_EQ(0, memcmp(buf, "abcd", 4));
}

TEST(RawOStream_Test, SeekpOverwrites)
{
    char buf[4] = {'a', 'b', 'c', 'd'};
    RawOStream out(buf, 4);

    EXPECT_EQ(CMNSTRM_OK, out.seekp(IABStreamPos(1)));
    EXPECT_EQ(CMNSTRM_OK, out.write("X", 1));
    EXPECT_EQ(CMNSTRM_OK, out.seekp(IABStreamOff(-1), std::ios_base::end));
    EXPECT_EQ(CMNSTRM_OK, out.write("Y", 1));
    EXPECT_EQ(0, memcmp(buf, "aXcY", 4));

    EXPECT_EQ(CMNSTRM_IO_FAIL, out.seekp(IABStreamOff(1), std::ios_base::end));
    EXPECT_TRUE(out.fail());
}

TEST(RawOStream_Test, OwnStorageCopyAndAssignment)
{
    RawOStream empty;
    EXPECT_TRUE(empty.buffer() == nullptr);

    RawOStream owned(static_cast<BitCount_t>(3));
    ASSERT_EQ(CMNSTRM_OK, owned.write("pqr", 3));

    RawOStream copy(owned);
    EXPECT_TRUE(copy.buffer() != owned.buffer());
    EXPECT_EQ(3u, copy.tellp());
    EXPECT_EQ(0, memcmp(copy.buffer(), "pqr", 3));

    RawOStream assigned;
    assigned = owned;
    EXPECT_EQ(3u, assigned.buffer_size());
    EXPECT_EQ(0, memcmp(assigned.buffer(), "pqr", 3));
}
