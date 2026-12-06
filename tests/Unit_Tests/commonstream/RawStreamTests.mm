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

// Unit tests for CommonStream::RawStream, RawIStream and RawOStream
// (src/lib/commonstream/rawstream): memory-buffer streams used by the ByteStream and BitStream
// reader and writer specializations.

#import <XCTest/XCTest.h>
#include <cstring>

#include "commonstream/rawstream/RawStream.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

// RawStream keeps its own state encoding (RawStream.h): bad 1, fail 2, eof 4.
// These are not libc++'s std::ios_base values (eofbit 2, failbit 4), so the tests use RawStream's.
static const std::ios_base::iostate kRawBad = static_cast<std::ios_base::iostate>(1);
static const std::ios_base::iostate kRawFail = static_cast<std::ios_base::iostate>(2);
static const std::ios_base::iostate kRawEof = static_cast<std::ios_base::iostate>(4);

@interface RawStreamTests : XCTestCase
@end

@implementation RawStreamTests

- (void)testDefaultConstructedIsEmptyAndGood
{
    RawStream s;
    XCTAssertTrue(s.buffer() == nullptr);
    XCTAssertEqual(s.buffer_size(), 0u);
    XCTAssertEqual(s.tell(), 0u);
    XCTAssertEqual(s.gcount(), 0u);
    XCTAssertTrue(s.good());
    XCTAssertFalse(s.fail());
    XCTAssertFalse(s.eof());
    XCTAssertFalse(s.bad());
}

- (void)testExternalBufferIsUsedWithoutCopy
{
    char buf[8] = {0};
    const char cbuf[4] = {1, 2, 3, 4};

    RawStream s(buf, 8);
    XCTAssertTrue(s.buffer() == buf);
    XCTAssertEqual(s.buffer_size(), 8u);

    RawStream cs(cbuf, 4);
    XCTAssertTrue(cs.buffer() == cbuf);
    XCTAssertEqual(cs.buffer_size(), 4u);

    // Dealloc leaves a buffer the stream does not own untouched.
    s.Dealloc();
    XCTAssertTrue(s.buffer() == buf);
    XCTAssertEqual(s.buffer_size(), 8u);
}

- (void)testOwnStorageIsAllocatedAndReleased
{
    RawStream s(16);
    XCTAssertTrue(s.buffer() != nullptr);
    XCTAssertEqual(s.buffer_size(), 16u);
    XCTAssertTrue(s.good());

    s.Dealloc();
    XCTAssertTrue(s.buffer() == nullptr);
    XCTAssertEqual(s.buffer_size(), 0u);

    // Init(size) on a stream that owns storage replaces it.
    XCTAssertEqual(s.Init(static_cast<BitCount_t>(4)), CMNSTRM_OK);
    XCTAssertTrue(s.buffer() != nullptr);
    XCTAssertEqual(s.buffer_size(), 4u);
    XCTAssertEqual(s.Init(static_cast<BitCount_t>(32)), CMNSTRM_OK);
    XCTAssertEqual(s.buffer_size(), 32u);
}

- (void)testCopyConstructorMakesAnIndependentCopy
{
    char buf[4] = {10, 20, 30, 40};
    RawStream a(buf, 4);
    XCTAssertEqual(a.seek(static_cast<BitCount_t>(2)), CMNSTRM_OK);
    a.setstate(kRawEof);

    RawStream b(a);
    if (b.buffer() == nullptr) { XCTFail(@"copy has no buffer"); return; }
    XCTAssertTrue(b.buffer() != buf);
    XCTAssertEqual(b.buffer_size(), 4u);
    XCTAssertEqual(memcmp(b.buffer(), buf, 4), 0);
    XCTAssertEqual(b.tell(), 2u);
    XCTAssertTrue(b.eof());

    b.buffer()[0] = 99;
    XCTAssertEqual(buf[0], 10);
}

- (void)testInitReuseKeepsALargeEnoughBuffer
{
    char src[4] = {1, 2, 3, 4};
    RawStream source(src, 4);

    RawStream big(16);
    char *bigStorage = big.buffer();
    XCTAssertEqual(big.InitReuse(source), CMNSTRM_OK);
    XCTAssertTrue(big.buffer() == bigStorage);
    XCTAssertEqual(big.buffer_size(), 4u);
    XCTAssertEqual(memcmp(big.buffer(), src, 4), 0);

    // Too small: new storage of the source's size (the allocator may hand back the same address).
    RawStream small(2);
    XCTAssertEqual(small.InitReuse(source), CMNSTRM_OK);
    if (small.buffer() == nullptr) { XCTFail(@"no storage"); return; }
    XCTAssertTrue(small.buffer() != src);
    XCTAssertEqual(small.buffer_size(), 4u);
    XCTAssertEqual(memcmp(small.buffer(), src, 4), 0);
}

- (void)testAssignmentCopiesAndSelfAssignmentIsANoOp
{
    char src[3] = {7, 8, 9};
    RawStream source(src, 3);
    XCTAssertEqual(source.seek(static_cast<BitCount_t>(1)), CMNSTRM_OK);

    RawStream target;
    target = source;
    if (target.buffer() == nullptr) { XCTFail(@"no buffer"); return; }
    XCTAssertEqual(target.buffer_size(), 3u);
    XCTAssertEqual(target.tell(), 1u);
    XCTAssertEqual(memcmp(target.buffer(), src, 3), 0);

    char *before = target.buffer();
    RawStream &alias = target;
    target = alias;
    XCTAssertTrue(target.buffer() == before);
    XCTAssertEqual(target.buffer_size(), 3u);
}

- (void)testStateBits
{
    RawStream s;
    s.setstate(kRawEof);
    XCTAssertTrue(s.eof());
    XCTAssertFalse(s.fail());
    XCTAssertFalse(s.good());
    XCTAssertEqual(s.rdstate(), kRawEof);

    s.setstate(kRawFail);
    XCTAssertTrue(s.fail());
    XCTAssertFalse(s.eof());

    s.setstate(kRawBad);
    XCTAssertTrue(s.bad());
    XCTAssertFalse(s.fail());

    s.clear();
    XCTAssertTrue(s.good());
    XCTAssertEqual(s.rdstate(), static_cast<std::ios_base::iostate>(0));

    // A bit outside eof, fail and bad sets bad and fail.
    s.setstate(static_cast<std::ios_base::iostate>(8));
    XCTAssertTrue(s.bad());
    XCTAssertTrue(s.fail());
}

- (void)testSeekToAbsolutePosition
{
    char buf[8] = {0};
    RawStream s(buf, 8);

    XCTAssertEqual(s.seek(static_cast<BitCount_t>(8)), CMNSTRM_OK);
    XCTAssertEqual(s.tell(), 8u);
    XCTAssertTrue(s.good());

    XCTAssertEqual(s.seek(static_cast<BitCount_t>(9)), CMNSTRM_IO_FAIL);
    XCTAssertEqual(s.tell(), 8u);
    XCTAssertTrue(s.fail());
}

- (void)testSeekRelativeToBeginCurrentAndEnd
{
    char buf[8] = {0};
    RawStream s(buf, 8);

    XCTAssertEqual(s.seek(static_cast<SBitCount_t>(3), std::ios_base::beg), CMNSTRM_OK);
    XCTAssertEqual(s.tell(), 3u);
    XCTAssertEqual(s.seek(static_cast<SBitCount_t>(2), std::ios_base::cur), CMNSTRM_OK);
    XCTAssertEqual(s.tell(), 5u);
    XCTAssertEqual(s.seek(static_cast<SBitCount_t>(-1), std::ios_base::end), CMNSTRM_OK);
    XCTAssertEqual(s.tell(), 7u);
    XCTAssertTrue(s.good());

    XCTAssertEqual(s.seek(static_cast<SBitCount_t>(-8), std::ios_base::cur), CMNSTRM_IO_FAIL);
    XCTAssertTrue(s.fail());
    XCTAssertEqual(s.tell(), 7u);

    s.clear();
    XCTAssertEqual(s.seek(static_cast<SBitCount_t>(1), std::ios_base::end), CMNSTRM_IO_FAIL);
    XCTAssertTrue(s.fail());
}

- (void)testIStreamReadGetAndEndOfBuffer
{
    const char data[5] = {'a', 'b', 'c', 'd', 'e'};
    RawIStream in(data, 5);

    char out[4] = {0};
    XCTAssertEqual(in.read(out, 3), CMNSTRM_OK);
    XCTAssertEqual(memcmp(out, "abc", 3), 0);
    XCTAssertEqual(in.gcount(), 3u);
    XCTAssertEqual(in.tellg(), 3u);

    char c = 0;
    XCTAssertEqual(in.get(c), CMNSTRM_OK);
    XCTAssertEqual(c, 'd');
    XCTAssertEqual(in.gcount(), 1u);

    // Asking for more than is left copies the rest and reports EOF.
    memset(out, 0, sizeof(out));
    XCTAssertEqual(in.read(out, 4), CMNSTRM_IO_EOF);
    XCTAssertEqual(out[0], 'e');
    XCTAssertEqual(in.gcount(), 1u);
    XCTAssertEqual(in.tellg(), 5u);
    XCTAssertTrue(in.eof());

    XCTAssertEqual(in.get(c), CMNSTRM_IO_EOF);
}

- (void)testIStreamSeekgAbsoluteAndRelative
{
    const char data[4] = {1, 2, 3, 4};
    RawIStream in(data, 4);

    XCTAssertEqual(in.seekg(IABStreamPos(2)), CMNSTRM_OK);
    char c = 0;
    XCTAssertEqual(in.get(c), CMNSTRM_OK);
    XCTAssertEqual(c, 3);

    XCTAssertEqual(in.seekg(IABStreamOff(-4), std::ios_base::end), CMNSTRM_OK);
    XCTAssertEqual(in.get(c), CMNSTRM_OK);
    XCTAssertEqual(c, 1);

    XCTAssertEqual(in.seekg(IABStreamPos(5)), CMNSTRM_IO_FAIL);
    XCTAssertTrue(in.fail());
}

- (void)testIStreamOwnStorageCopyAndAssignment
{
    RawIStream empty;
    XCTAssertTrue(empty.buffer() == nullptr);

    RawIStream owned(static_cast<BitCount_t>(6));
    if (owned.buffer() == nullptr) { XCTFail(@"no storage"); return; }
    memcpy(owned.buffer(), "xyzuvw", 6);

    RawIStream copy(owned);
    XCTAssertTrue(copy.buffer() != owned.buffer());
    char out[6] = {0};
    XCTAssertEqual(copy.read(out, 6), CMNSTRM_OK);
    XCTAssertEqual(memcmp(out, "xyzuvw", 6), 0);

    RawIStream assigned;
    assigned = owned;
    XCTAssertEqual(assigned.buffer_size(), 6u);
    XCTAssertEqual(memcmp(assigned.buffer(), "xyzuvw", 6), 0);
}

- (void)testOStreamWriteAndOverflow
{
    char buf[4] = {0};
    RawOStream out(buf, 4);

    XCTAssertEqual(out.write("ab", 2), CMNSTRM_OK);
    XCTAssertEqual(out.gcount(), 2u);
    XCTAssertEqual(out.tellp(), 2u);

    // Writing past the end copies what fits and reports EOF.
    XCTAssertEqual(out.write("cdef", 4), CMNSTRM_IO_EOF);
    XCTAssertEqual(out.gcount(), 2u);
    XCTAssertEqual(out.tellp(), 4u);
    XCTAssertTrue(out.eof());
    XCTAssertEqual(memcmp(buf, "abcd", 4), 0);
}

- (void)testOStreamSeekpOverwrites
{
    char buf[4] = {'a', 'b', 'c', 'd'};
    RawOStream out(buf, 4);

    XCTAssertEqual(out.seekp(IABStreamPos(1)), CMNSTRM_OK);
    XCTAssertEqual(out.write("X", 1), CMNSTRM_OK);
    XCTAssertEqual(out.seekp(IABStreamOff(-1), std::ios_base::end), CMNSTRM_OK);
    XCTAssertEqual(out.write("Y", 1), CMNSTRM_OK);
    XCTAssertEqual(memcmp(buf, "aXcY", 4), 0);

    XCTAssertEqual(out.seekp(IABStreamOff(1), std::ios_base::end), CMNSTRM_IO_FAIL);
    XCTAssertTrue(out.fail());
}

- (void)testOStreamOwnStorageCopyAndAssignment
{
    RawOStream empty;
    XCTAssertTrue(empty.buffer() == nullptr);

    RawOStream owned(static_cast<BitCount_t>(3));
    XCTAssertEqual(owned.write("pqr", 3), CMNSTRM_OK);

    RawOStream copy(owned);
    XCTAssertTrue(copy.buffer() != owned.buffer());
    XCTAssertEqual(copy.tellp(), 3u);
    XCTAssertEqual(memcmp(copy.buffer(), "pqr", 3), 0);

    RawOStream assigned;
    assigned = owned;
    XCTAssertEqual(assigned.buffer_size(), 3u);
    XCTAssertEqual(memcmp(assigned.buffer(), "pqr", 3), 0);
}

@end
