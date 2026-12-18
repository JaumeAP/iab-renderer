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

// Unit tests for CommonStream::RawStream, RawIStream and RawOStream
// (src/lib/commonstream/rawstream): memory-buffer streams used by the
// ByteStream and BitStream reader and writer specializations.

#include <catch2/catch_test_macros.hpp>
#include "commonstream/stream/StreamDefines.h"
#include "commonstream/stream/StreamPos.h"
#include "selfcheck_format.h"
#include <cstring>
#include <ios>

#include "commonstream/rawstream/RawStream.h"
#include "commonstream/rawstream/RawIStream.h"
#include "commonstream/rawstream/RawOStream.h"

using namespace CommonStream;

// RawStream keeps its own state encoding (RawStream.h): bad 1, fail 2, eof 4.
// These are not libc++'s std::ios_base values (eofbit 2, failbit 4), so the
// tests use RawStream's.
static const std::ios_base::iostate kRawBad =
    static_cast<std::ios_base::iostate>(1);
static const std::ios_base::iostate kRawFail =
    static_cast<std::ios_base::iostate>(2);
static const std::ios_base::iostate kRawEof =
    static_cast<std::ios_base::iostate>(4);

TEST_CASE("RawStreamTests: DefaultConstructedIsEmptyAndGood") {
  RawStream const s;
  CHECK((s.buffer() == nullptr));
  CHECK((s.buffer_size()) == (0u));
  CHECK((s.tell()) == (0u));
  CHECK((s.gcount()) == (0u));
  CHECK((s.good()));
  CHECK_FALSE((s.fail()));
  CHECK_FALSE((s.eof()));
  CHECK_FALSE((s.bad()));
}

TEST_CASE("RawStreamTests: ExternalBufferIsUsedWithoutCopy") {
  char buf[8] = {0};
  const char cbuf[4] = {1, 2, 3, 4};

  RawStream s(buf, 8);
  CHECK((s.buffer() == buf));
  CHECK((s.buffer_size()) == (8u));

  RawStream const cs(cbuf, 4);
  CHECK((cs.buffer() == cbuf));
  CHECK((cs.buffer_size()) == (4u));

  // Dealloc leaves a buffer the stream does not own untouched.
  s.Dealloc();
  CHECK((s.buffer() == buf));
  CHECK((s.buffer_size()) == (8u));
}

TEST_CASE("RawStreamTests: OwnStorageIsAllocatedAndReleased") {
  RawStream s(16);
  CHECK((s.buffer() != nullptr));
  CHECK((s.buffer_size()) == (16u));
  CHECK((s.good()));

  s.Dealloc();
  CHECK((s.buffer() == nullptr));
  CHECK((s.buffer_size()) == (0u));

  // Init(size) on a stream that owns storage replaces it.
  CHECK((s.Init(static_cast<BitCount_t>(4))) == (CMNSTRM_OK));
  CHECK((s.buffer() != nullptr));
  CHECK((s.buffer_size()) == (4u));
  CHECK((s.Init(static_cast<BitCount_t>(32))) == (CMNSTRM_OK));
  CHECK((s.buffer_size()) == (32u));
}

TEST_CASE("RawStreamTests: CopyConstructorMakesAnIndependentCopy") {
  char buf[4] = {10, 20, 30, 40};
  RawStream a(buf, 4);
  CHECK((a.seek(static_cast<BitCount_t>(2))) == (CMNSTRM_OK));
  a.setstate(kRawEof);

  RawStream const b(a);
  if (b.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("copy has no buffer"));
    return;
  }
  CHECK((b.buffer() != buf));
  CHECK((b.buffer_size()) == (4u));
  CHECK((memcmp(b.buffer(), buf, 4)) == (0));
  CHECK((b.tell()) == (2u));
  CHECK((b.eof()));

  b.buffer()[0] = 99;
  CHECK((buf[0]) == (10));
}

TEST_CASE("RawStreamTests: InitReuseKeepsALargeEnoughBuffer") {
  char src[4] = {1, 2, 3, 4};
  RawStream const source(src, 4);

  RawStream big(16);
  char const *bigStorage = big.buffer();
  CHECK((big.InitReuse(source)) == (CMNSTRM_OK));
  CHECK((big.buffer() == bigStorage));
  CHECK((big.buffer_size()) == (4u));
  CHECK((memcmp(big.buffer(), src, 4)) == (0));

  // Too small: new storage of the source's size (the allocator may hand back
  // the same address).
  RawStream small(2);
  CHECK((small.InitReuse(source)) == (CMNSTRM_OK));
  if (small.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no storage"));
    return;
  }
  CHECK((small.buffer() != src));
  CHECK((small.buffer_size()) == (4u));
  CHECK((memcmp(small.buffer(), src, 4)) == (0));
}

TEST_CASE("RawStreamTests: AssignmentCopiesAndSelfAssignmentIsANoOp") {
  char src[3] = {7, 8, 9};
  RawStream source(src, 3);
  CHECK((source.seek(static_cast<BitCount_t>(1))) == (CMNSTRM_OK));

  RawStream target;
  target = source;
  if (target.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no buffer"));
    return;
  }
  CHECK((target.buffer_size()) == (3u));
  CHECK((target.tell()) == (1u));
  CHECK((memcmp(target.buffer(), src, 3)) == (0));

  char const *before = target.buffer();
  RawStream const &alias = target;
  target = alias;
  CHECK((target.buffer() == before));
  CHECK((target.buffer_size()) == (3u));
}

TEST_CASE("RawStreamTests: StateBits") {
  RawStream s;
  s.setstate(kRawEof);
  CHECK((s.eof()));
  CHECK_FALSE((s.fail()));
  CHECK_FALSE((s.good()));
  CHECK((s.rdstate()) == (kRawEof));

  s.setstate(kRawFail);
  CHECK((s.fail()));
  CHECK_FALSE((s.eof()));

  s.setstate(kRawBad);
  CHECK((s.bad()));
  CHECK_FALSE((s.fail()));

  s.clear();
  CHECK((s.good()));
  CHECK((s.rdstate()) == (static_cast<std::ios_base::iostate>(0)));

  // A bit outside eof, fail and bad sets bad and fail.
  s.setstate(static_cast<std::ios_base::iostate>(8));
  CHECK((s.bad()));
  CHECK((s.fail()));
}

TEST_CASE("RawStreamTests: SeekToAbsolutePosition") {
  char buf[8] = {0};
  RawStream s(buf, 8);

  CHECK((s.seek(static_cast<BitCount_t>(8))) == (CMNSTRM_OK));
  CHECK((s.tell()) == (8u));
  CHECK((s.good()));

  CHECK((s.seek(static_cast<BitCount_t>(9))) == (CMNSTRM_IO_FAIL));
  CHECK((s.tell()) == (8u));
  CHECK((s.fail()));
}

TEST_CASE("RawStreamTests: SeekRelativeToBeginCurrentAndEnd") {
  char buf[8] = {0};
  RawStream s(buf, 8);

  CHECK((s.seek(static_cast<SBitCount_t>(3), std::ios_base::beg)) ==
        (CMNSTRM_OK));
  CHECK((s.tell()) == (3u));
  CHECK((s.seek(static_cast<SBitCount_t>(2), std::ios_base::cur)) ==
        (CMNSTRM_OK));
  CHECK((s.tell()) == (5u));
  CHECK((s.seek(static_cast<SBitCount_t>(-1), std::ios_base::end)) ==
        (CMNSTRM_OK));
  CHECK((s.tell()) == (7u));
  CHECK((s.good()));

  CHECK((s.seek(static_cast<SBitCount_t>(-8), std::ios_base::cur)) ==
        (CMNSTRM_IO_FAIL));
  CHECK((s.fail()));
  CHECK((s.tell()) == (7u));

  s.clear();
  CHECK((s.seek(static_cast<SBitCount_t>(1), std::ios_base::end)) ==
        (CMNSTRM_IO_FAIL));
  CHECK((s.fail()));
}

TEST_CASE("RawStreamTests: IStreamReadGetAndEndOfBuffer") {
  const char data[5] = {'a', 'b', 'c', 'd', 'e'};
  RawIStream in(data, 5);

  char out[4] = {0};
  CHECK((in.read(out, 3)) == (CMNSTRM_OK));
  CHECK((memcmp(out, "abc", 3)) == (0));
  CHECK((in.gcount()) == (3u));
  CHECK((in.tellg()) == (3u));

  char c = 0;
  CHECK((in.get(c)) == (CMNSTRM_OK));
  CHECK((c) == ('d'));
  CHECK((in.gcount()) == (1u));

  // Asking for more than is left copies the rest and reports EOF.
  memset(out, 0, sizeof(out));
  CHECK((in.read(out, 4)) == (CMNSTRM_IO_EOF));
  CHECK((out[0]) == ('e'));
  CHECK((in.gcount()) == (1u));
  CHECK((in.tellg()) == (5u));
  CHECK((in.eof()));

  CHECK((in.get(c)) == (CMNSTRM_IO_EOF));
}

TEST_CASE("RawStreamTests: IStreamSeekgAbsoluteAndRelative") {
  const char data[4] = {1, 2, 3, 4};
  RawIStream in(data, 4);

  CHECK((in.seekg(IABStreamPos(2))) == (CMNSTRM_OK));
  char c = 0;
  CHECK((in.get(c)) == (CMNSTRM_OK));
  CHECK((c) == (3));

  CHECK((in.seekg(IABStreamOff(-4), std::ios_base::end)) == (CMNSTRM_OK));
  CHECK((in.get(c)) == (CMNSTRM_OK));
  CHECK((c) == (1));

  CHECK((in.seekg(IABStreamPos(5))) == (CMNSTRM_IO_FAIL));
  CHECK((in.fail()));
}

TEST_CASE("RawStreamTests: IStreamOwnStorageCopyAndAssignment") {
  RawIStream const empty;
  CHECK((empty.buffer() == nullptr));

  RawIStream const owned(static_cast<BitCount_t>(6));
  if (owned.buffer() == nullptr) {
    FAIL_CHECK(SelfcheckFormat("no storage"));
    return;
  }
  memcpy(owned.buffer(), "xyzuvw", 6);

  RawIStream copy(owned);
  CHECK((copy.buffer() != owned.buffer()));
  char out[6] = {0};
  CHECK((copy.read(out, 6)) == (CMNSTRM_OK));
  CHECK((memcmp(out, "xyzuvw", 6)) == (0));

  RawIStream assigned;
  assigned = owned;
  CHECK((assigned.buffer_size()) == (6u));
  CHECK((memcmp(assigned.buffer(), "xyzuvw", 6)) == (0));
}

TEST_CASE("RawStreamTests: OStreamWriteAndOverflow") {
  char buf[4] = {0};
  RawOStream out(buf, 4);

  CHECK((out.write("ab", 2)) == (CMNSTRM_OK));
  CHECK((out.gcount()) == (2u));
  CHECK((out.tellp()) == (2u));

  // Writing past the end copies what fits and reports EOF.
  CHECK((out.write("cdef", 4)) == (CMNSTRM_IO_EOF));
  CHECK((out.gcount()) == (2u));
  CHECK((out.tellp()) == (4u));
  CHECK((out.eof()));
  CHECK((memcmp(buf, "abcd", 4)) == (0));
}

TEST_CASE("RawStreamTests: OStreamSeekpOverwrites") {
  char buf[4] = {'a', 'b', 'c', 'd'};
  RawOStream out(buf, 4);

  CHECK((out.seekp(IABStreamPos(1))) == (CMNSTRM_OK));
  CHECK((out.write("X", 1)) == (CMNSTRM_OK));
  CHECK((out.seekp(IABStreamOff(-1), std::ios_base::end)) == (CMNSTRM_OK));
  CHECK((out.write("Y", 1)) == (CMNSTRM_OK));
  CHECK((memcmp(buf, "aXcY", 4)) == (0));

  CHECK((out.seekp(IABStreamOff(1), std::ios_base::end)) == (CMNSTRM_IO_FAIL));
  CHECK((out.fail()));
}

TEST_CASE("RawStreamTests: OStreamOwnStorageCopyAndAssignment") {
  RawOStream const empty;
  CHECK((empty.buffer() == nullptr));

  RawOStream owned(static_cast<BitCount_t>(3));
  CHECK((owned.write("pqr", 3)) == (CMNSTRM_OK));

  RawOStream const copy(owned);
  CHECK((copy.buffer() != owned.buffer()));
  CHECK((copy.tellp()) == (3u));
  CHECK((memcmp(copy.buffer(), "pqr", 3)) == (0));

  RawOStream assigned;
  assigned = owned;
  CHECK((assigned.buffer_size()) == (3u));
  CHECK((memcmp(assigned.buffer(), "pqr", 3)) == (0));
}
