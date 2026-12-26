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

//
//  MD5Generator_Test.cpp
//  bsTest_Pause
//  Created by Ton Kalker on 6/16/14.
//
//

#include <fstream>
#include <cstdint>
#include <iomanip>
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <sstream>
#include <ios>
#include "commonstream/hash/HashGenerator.h"
#include "commonstream/hash/MD5Generator.h"
#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"
#include "commonstream/bytestream/ByteStreamReaderT.h"
#include "commonstream/bytestream/ByteStreamWriterT.h"

using namespace CommonStream;

#define TEST_STR "123"
#define HASH_VAL "202cb962ac59075b964b07152d234b70"

namespace {
class MD5GeneratorTest {
public:
  MD5GeneratorTest() { SetUp(); }
  ~MD5GeneratorTest() { TearDown(); }

protected:
  // void SetUp() to init variables
  void SetUp() {}

  void TearDown() {}

  template <typename T> void TestWrite() {
    std::ofstream outputStream("testmd5.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      MD5Generator *hash = new MD5Generator();

      T *bsw = new T(outputStream);
      bsw->setHashGenerator(hash);

      hash->start();

      std::string test1 = TEST_STR;
      uint64_t count = 0;
      uint64_t const len = test1.length();

      while (count < len) {
        uint8_t const testChar = static_cast<uint8_t>(test1[count]);
        bsw->write(testChar);
        count++;
      }

      hash->stop();

      uint64_t const hashSize = hash->getHashSize();
      uint8_t *hashVal = new uint8_t[hashSize];

      hash->getHash(hashVal);

      std::string hashTestResult;
      std::stringstream sstream;

      for (uint64_t i = 0; i < hashSize; i++) {
        uint32_t const testChar = hashVal[i];
        sstream << std::hex << std::setw(2) << std::setfill('0') << testChar;
      }

      hashTestResult = sstream.str();

      std::string hashTestVal = HASH_VAL;
      REQUIRE((hashTestVal) == (hashTestResult));

      bsw->setHashGenerator(nullptr);

      delete bsw;
      delete hash;
      delete[] hashVal;

      outputStream.flush();
      outputStream.close();
    }
  }

  template <typename T> void TestRead() {
    std::ifstream inputStream("testmd5.bin",
                              std::ifstream::in | std::ifstream::binary);

    if (inputStream.good()) {
      MD5Generator *hash = new MD5Generator();

      T *bsr = new T(inputStream);

      bsr->setHashGenerator(hash);

      hash->start();

      std::string testStr = TEST_STR;
      std::string stringRead;

      uint64_t count = 0;
      uint64_t const len = testStr.length();

      while (count < len) {
        uint8_t testChar = 0;
        bsr->read(testChar);
        stringRead += static_cast<char>(testChar);
        count++;
      }

      REQUIRE((testStr) == (stringRead));

      hash->stop();

      uint64_t const hashSize = hash->getHashSize();
      uint8_t *hashVal = new uint8_t[hashSize];

      hash->getHash(hashVal);

      std::string hashTestResult;
      std::stringstream sstream;

      for (uint64_t i = 0; i < hashSize; i++) {
        uint32_t const testChar = hashVal[i];
        sstream << std::hex << std::setw(2) << std::setfill('0') << testChar;
      }

      hashTestResult = sstream.str();

      std::string hashTestVal = HASH_VAL;

      REQUIRE((hashTestVal) == (hashTestResult));

      bsr->setHashGenerator(nullptr);

      delete bsr;
      delete hash;
      delete[] hashVal;

      inputStream.close();
    }
  }

  template <typename T> void TestStateChanges() {
    std::ofstream outputStream("testmd5_state.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      MD5Generator *hash = new MD5Generator();

      T *bsw = new T(outputStream);
      bsw->setHashGenerator(hash);

      // Test initial state
      // When we create a MD5Generator class
      // it automatically starts hashing
      //
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Stopped));

      // Test all valid state transitions
      //
      // 1) Stopped -> Stopped
      REQUIRE((hash->stop()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Stopped));

      // 2) Stopped -> Started
      REQUIRE((hash->start()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Started));

      // 3) Started -> Started
      REQUIRE((hash->start()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Started));

      // 4) Started -> Paused
      REQUIRE((hash->pause()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Paused));

      // 7) Paused -> Started
      REQUIRE((hash->start()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Started));

      // 5) Started -> Stopped
      REQUIRE((hash->stop()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Stopped));

      // Reset to test more cases
      // 2) Stopped -> Started
      REQUIRE((hash->start()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Started));

      // 6) Paused -> Paused
      REQUIRE((hash->pause()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Paused));

      // 8) Paused -> Stopped
      REQUIRE((hash->stop()) == (true));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Stopped));

      // Test invalid state transitions
      //

      // Stopped -> Paused
      REQUIRE((hash->pause()) == (false));
      REQUIRE((hash->getState()) == (HashGenerator::eHashState_Stopped));

      bsw->setHashGenerator(nullptr);

      delete bsw;
      delete hash;

      outputStream.flush();
      outputStream.close();
    }
  }
};
} // namespace

TEST_CASE_METHOD(MD5GeneratorTest, "MD5GeneratorTest.MD5GeneratorTest_Case1") {
  TestWrite<BitStreamWriterT<std::ofstream>>();
  TestRead<BitStreamReaderT<std::ifstream>>();
  TestStateChanges<BitStreamWriterT<std::ofstream>>();

  TestWrite<ByteStreamWriterT<std::ofstream>>();
  TestRead<ByteStreamReaderT<std::ifstream>>();
  TestStateChanges<ByteStreamWriterT<std::ofstream>>();
}
