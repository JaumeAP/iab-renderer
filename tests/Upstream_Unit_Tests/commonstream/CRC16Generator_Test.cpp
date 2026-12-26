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
//  CRC16Generator_Test.cpp
//  bsTest_Pause
//  Created by Ton Kalker on 6/16/14.
//
//

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <string>
#include <cstdint>
#include <cstring>
#include "commonstream/hash/CRC16.h"
#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"
#include "commonstream/hash/CRCGenerator.h"

using namespace CommonStream;

#define TEST_STR "123"
#define CRC_VAL 0x865e

namespace {
class CRC16GeneratorTest {
public:
  CRC16GeneratorTest() { SetUp(); }
  ~CRC16GeneratorTest() { TearDown(); }

protected:
  // void SetUp() to init variables
  void SetUp() {}

  void TearDown() {}

  void TestWrite() {
    std::ofstream outputStream("testCRC16.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      CRC16Generator *crc = new CRC16Generator();

      BitStreamWriterT<std::ofstream> *bsw =
          new BitStreamWriterT<std::ofstream>(outputStream);
      bsw->setCRCGenerator(crc);

      crc->start();

      std::string test1 = TEST_STR;
      uint64_t count = 0;
      uint64_t const len = test1.length();

      while (count < len) {
        uint8_t const testChar = static_cast<uint8_t>(test1[count]);
        bsw->write(testChar, 8);

        count++;
      }

      crc->stop();

      uint32_t const crcRegSize = crc->getCRCRegisterSize();
      uint8_t *crcReg = new uint8_t[crcRegSize];

      bool const success = crc->getCRCRegister(crcReg);

      REQUIRE((success));

      uint16_t crc_val = CRC_VAL;

      int32_t const result = memcmp(&crc_val, crcReg, crcRegSize);
      REQUIRE((result == 0));

      bsw->setCRCGenerator(nullptr);

      delete bsw;
      delete crc;
      delete[] crcReg;

      outputStream.flush();
      outputStream.close();
    }
  }

  void TestRead() {
    std::ifstream inputStream("testCRC16.bin",
                              std::ifstream::in | std::ifstream::binary);

    if (inputStream.good()) {
      CRC16Generator *crc = new CRC16Generator();

      BitStreamReaderT<std::ifstream> *bsr =
          new BitStreamReaderT<std::ifstream>(inputStream);

      bsr->setCRCGenerator(crc);

      crc->start();

      std::string const testStr = TEST_STR;
      std::string stringRead;

      uint64_t count = 0;
      uint64_t const len = testStr.length();

      while (count < len) {
        uint8_t testChar = 0;
        bsr->read(testChar);
        stringRead += static_cast<char>(testChar);
        count++;
      }

      REQUIRE((testStr == stringRead));

      crc->stop();

      uint32_t const crcRegSize = crc->getCRCRegisterSize();
      uint8_t *crcReg = new uint8_t[crcRegSize];

      bool const success = crc->getCRCRegister(crcReg);

      REQUIRE((success));

      uint16_t crc_val = CRC_VAL;

      int32_t const result = memcmp(&crc_val, crcReg, crcRegSize);
      REQUIRE((result == 0));

      bsr->setCRCGenerator(nullptr);

      delete bsr;
      delete crc;
      delete[] crcReg;

      inputStream.close();
    }
  }

  void TestStateChanges() {
    std::ofstream outputStream("testmd5_state.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      CRC16Generator *crc = new CRC16Generator();

      BitStreamWriterT<std::ofstream> *bsw =
          new BitStreamWriterT<std::ofstream>(outputStream);
      bsw->setCRCGenerator(crc);

      // Test initial state
      //
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Stopped));

      // Test all valid state transitions
      //
      // 1) Stopped -> Stopped
      REQUIRE((crc->stop()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Stopped));

      // 2) Stopped -> Started
      REQUIRE((crc->start()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Started));

      // 3) Started -> Started
      REQUIRE((crc->start()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Started));

      // 4) Started -> Paused
      REQUIRE((crc->pause()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Paused));

      // 7) Paused -> Started
      REQUIRE((crc->start()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Started));

      // 5) Started -> Stopped
      REQUIRE((crc->stop()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Stopped));

      // Reset to test more cases
      // 2) Stopped -> Started
      REQUIRE((crc->start()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Started));

      // 6) Paused -> Paused
      REQUIRE((crc->pause()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Paused));

      // 8) Paused -> Stopped
      REQUIRE((crc->stop()) == (true));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Stopped));

      // Test invalid state transitions
      //

      // Stopped -> Paused
      REQUIRE((crc->pause()) == (false));
      REQUIRE((crc->getState()) == (CRCGenerator::eCRCState_Stopped));

      bsw->setCRCGenerator(nullptr);

      delete bsw;
      delete crc;

      outputStream.flush();
      outputStream.close();
    }
  }
};
} // namespace

TEST_CASE_METHOD(CRC16GeneratorTest,
                 "CRC16GeneratorTest.CRC16GeneratorTest_Case1") {
  TestWrite();
  TestRead();
  TestStateChanges();
}
