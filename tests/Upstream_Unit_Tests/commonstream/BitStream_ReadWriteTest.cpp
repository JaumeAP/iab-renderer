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
//  BitStream_ReadWriteTest.cpp
//  bsTest_Pause
//  Created by Ton Kalker on 6/16/14.
//
//

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <cstdint>
#include "commonstream/bitstream/BitStreamReaderT.h"
#include "commonstream/bitstream/BitStreamWriterT.h"

using namespace CommonStream;

namespace {
class BitStream_ReadWriteTest {
public:
  BitStream_ReadWriteTest() { SetUp(); }
  ~BitStream_ReadWriteTest() { TearDown(); }

protected:
  // void SetUp() to init variables
  void SetUp() {}

  void TearDown() {}

  void TestWrite1() {
    std::ofstream outputStream("BitStream_ReadWriteTest_Case1.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      BitStreamWriterT<std::ofstream> *bsw =
          new BitStreamWriterT<std::ofstream>(outputStream);

      uint64_t bitCount = 0;

      bsw->write((uint32_t)1, 8);

      bitCount = bsw->getBitCount();
      REQUIRE((8) == (bitCount));

      bsw->write((uint32_t)0x11, 9);

      bitCount = bsw->getBitCount();
      REQUIRE((17) == (bitCount));

      bsw->write((uint32_t)0x1, 7);

      bitCount = bsw->getBitCount();
      REQUIRE((24) == (bitCount));

      bsw->write((uint32_t)0x11, 16);

      bitCount = bsw->getBitCount();
      REQUIRE((40) == (bitCount));

      bsw->write((uint32_t)0x11, 24);

      bitCount = bsw->getBitCount();
      REQUIRE((64) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((65) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((66) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((67) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((68) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((69) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((70) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((71) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((72) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((73) == (bitCount));

      bsw->write((uint32_t)0x1, 7);

      bitCount = bsw->getBitCount();
      REQUIRE((80) == (bitCount));

      bsw->write((uint32_t)0x1, 8);

      bitCount = bsw->getBitCount();
      REQUIRE((88) == (bitCount));

      bsw->write((uint32_t)0x1, 1);

      bitCount = bsw->getBitCount();
      REQUIRE((89) == (bitCount));

      bsw->write((uint32_t)0x1, 2);

      bitCount = bsw->getBitCount();
      REQUIRE((91) == (bitCount));

      bsw->write((uint32_t)0x1, 3);

      bitCount = bsw->getBitCount();
      REQUIRE((94) == (bitCount));

      bsw->write((uint32_t)0x1, 4);

      bitCount = bsw->getBitCount();
      REQUIRE((98) == (bitCount));

      bsw->write((uint32_t)0x1, 5);

      bitCount = bsw->getBitCount();
      REQUIRE((103) == (bitCount));

      bsw->write((uint32_t)0x1, 6);

      bitCount = bsw->getBitCount();
      REQUIRE((109) == (bitCount));

      bsw->write((uint32_t)0x1, 7);

      bitCount = bsw->getBitCount();
      REQUIRE((116) == (bitCount));

      bsw->write((uint32_t)0x1, 8);

      bitCount = bsw->getBitCount();
      REQUIRE((124) == (bitCount));

      bsw->write((uint32_t)0x1, 9);

      bitCount = bsw->getBitCount();
      REQUIRE((133) == (bitCount));

      bsw->write((uint32_t)0x1, 10);

      bitCount = bsw->getBitCount();
      REQUIRE((143) == (bitCount));

      bsw->write((uint32_t)0x1, 11);

      bitCount = bsw->getBitCount();
      REQUIRE((154) == (bitCount));

      bsw->write((uint32_t)0x1, 12);

      bitCount = bsw->getBitCount();
      REQUIRE((166) == (bitCount));

      bsw->write((uint32_t)0x1, 13);

      bitCount = bsw->getBitCount();
      REQUIRE((179) == (bitCount));

      bsw->write((uint32_t)0x1, 14);

      bitCount = bsw->getBitCount();
      REQUIRE((193) == (bitCount));

      bsw->write((uint32_t)0x1, 15);

      bitCount = bsw->getBitCount();
      REQUIRE((208) == (bitCount));

      bsw->write((uint32_t)0x1, 16);

      bitCount = bsw->getBitCount();
      REQUIRE((224) == (bitCount));

      bsw->write((uint32_t)0x1, 17);

      bitCount = bsw->getBitCount();
      REQUIRE((241) == (bitCount));

      bsw->write((uint32_t)0x1, 18);

      bitCount = bsw->getBitCount();
      REQUIRE((259) == (bitCount));

      bsw->write((uint32_t)0x1, 19);

      bitCount = bsw->getBitCount();
      REQUIRE((278) == (bitCount));

      bsw->write((uint32_t)0x1, 20);

      bitCount = bsw->getBitCount();
      REQUIRE((298) == (bitCount));

      bsw->write((uint32_t)0x1, 21);

      bitCount = bsw->getBitCount();
      REQUIRE((319) == (bitCount));

      bsw->write((uint32_t)0x1, 22);

      bitCount = bsw->getBitCount();
      REQUIRE((341) == (bitCount));

      bsw->write((uint32_t)0x1, 23);

      bitCount = bsw->getBitCount();
      REQUIRE((364) == (bitCount));

      bsw->write((uint32_t)0x1, 24);

      bitCount = bsw->getBitCount();
      REQUIRE((388) == (bitCount));

      bsw->write((uint32_t)0x1, 25);

      bitCount = bsw->getBitCount();
      REQUIRE((413) == (bitCount));

      bsw->write((uint32_t)0x1, 26);

      bitCount = bsw->getBitCount();
      REQUIRE((439) == (bitCount));

      bsw->write((uint32_t)0x1, 27);

      bitCount = bsw->getBitCount();
      REQUIRE((466) == (bitCount));

      bsw->write((uint32_t)0x1, 28);

      bitCount = bsw->getBitCount();
      REQUIRE((494) == (bitCount));

      bsw->write((uint32_t)0x1, 29);

      bitCount = bsw->getBitCount();
      REQUIRE((523) == (bitCount));

      bsw->write((uint32_t)0x1, 30);

      bitCount = bsw->getBitCount();
      REQUIRE((553) == (bitCount));

      bsw->write((uint32_t)0x1, 31);

      bitCount = bsw->getBitCount();
      REQUIRE((584) == (bitCount));

      bsw->write((uint32_t)0x1, 32);

      bitCount = bsw->getBitCount();
      REQUIRE((616) == (bitCount));

      outputStream.close();
      delete bsw;
    }
  }

  void TestRead1() {
    std::ifstream inputStream("BitStream_ReadWriteTest_Case1.bin",
                              std::ifstream::in | std::ifstream::binary);

    if (inputStream.good()) {
      BitStreamReaderT<std::ifstream> bsr(inputStream);

      uint64_t bitCount = 0;
      uint32_t readBits = 0;

      bsr.read(readBits, 8);
      REQUIRE((1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((8) == (bitCount));

      bsr.read(readBits, 9);
      REQUIRE((0x11) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((17) == (bitCount));

      bsr.read(readBits, 7);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((24) == (bitCount));

      bsr.read(readBits, 16);
      REQUIRE((0x11) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((40) == (bitCount));

      bsr.read(readBits, 24);
      REQUIRE((0x11) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((64) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((65) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((66) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((67) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((68) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((69) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((70) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((71) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((72) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((73) == (bitCount));

      bsr.read(readBits, 7);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((80) == (bitCount));

      bsr.read(readBits, 8);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((88) == (bitCount));

      bsr.read(readBits, 1);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((89) == (bitCount));

      bsr.read(readBits, 2);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((91) == (bitCount));

      bsr.read(readBits, 3);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((94) == (bitCount));

      bsr.read(readBits, 4);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((98) == (bitCount));

      bsr.read(readBits, 5);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((103) == (bitCount));

      bsr.read(readBits, 6);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((109) == (bitCount));

      bsr.read(readBits, 7);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((116) == (bitCount));

      bsr.read(readBits, 8);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((124) == (bitCount));

      bsr.read(readBits, 9);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((133) == (bitCount));

      bsr.read(readBits, 10);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((143) == (bitCount));

      bsr.read(readBits, 11);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((154) == (bitCount));

      bsr.read(readBits, 12);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((166) == (bitCount));

      bsr.read(readBits, 13);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((179) == (bitCount));

      bsr.read(readBits, 14);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((193) == (bitCount));

      bsr.read(readBits, 15);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((208) == (bitCount));

      bsr.read(readBits, 16);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((224) == (bitCount));

      bsr.read(readBits, 17);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((241) == (bitCount));

      bsr.read(readBits, 18);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((259) == (bitCount));

      bsr.read(readBits, 19);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((278) == (bitCount));

      bsr.read(readBits, 20);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((298) == (bitCount));

      bsr.read(readBits, 21);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((319) == (bitCount));

      bsr.read(readBits, 22);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((341) == (bitCount));

      bsr.read(readBits, 23);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((364) == (bitCount));

      bsr.read(readBits, 24);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((388) == (bitCount));

      bsr.read(readBits, 25);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((413) == (bitCount));

      bsr.read(readBits, 26);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((439) == (bitCount));

      bsr.read(readBits, 27);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((466) == (bitCount));

      bsr.read(readBits, 28);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((494) == (bitCount));

      bsr.read(readBits, 29);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((523) == (bitCount));

      bsr.read(readBits, 30);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((553) == (bitCount));

      bsr.read(readBits, 31);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((584) == (bitCount));

      bsr.read(readBits, 32);
      REQUIRE((0x1) == (readBits));

      bitCount = bsr.getBitCount();
      REQUIRE((616) == (bitCount));

      inputStream.close();
    }
  }

  void TestWrite2() {
    std::ofstream outputStream("BitStream_ReadWriteTest_Case2.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      BitStreamWriterT<std::ofstream> *bsw =
          new BitStreamWriterT<std::ofstream>(outputStream);

      uint64_t bitCount = 0;

      bsw->write(true);

      bitCount = bsw->getBitCount();
      REQUIRE((1) == (bitCount));

      bsw->write(false);

      bitCount = bsw->getBitCount();
      REQUIRE((2) == (bitCount));

      bsw->write((uint8_t)1);

      bitCount = bsw->getBitCount();
      REQUIRE((10) == (bitCount));

      bsw->write((uint8_t)0xFF);

      bitCount = bsw->getBitCount();
      REQUIRE((18) == (bitCount));

      bsw->write((uint32_t)1);

      bitCount = bsw->getBitCount();
      REQUIRE((50) == (bitCount));

      bsw->write((uint32_t)0xFFFFFFFF);

      bitCount = bsw->getBitCount();
      REQUIRE((82) == (bitCount));

      bsw->write((uint64_t)0);

      bitCount = bsw->getBitCount();
      REQUIRE((146) == (bitCount));

      bsw->write((uint64_t)0xFFFFFFFFFFFFFFFF);

      bitCount = bsw->getBitCount();
      REQUIRE((210) == (bitCount));

      bsw->align();
      bitCount = bsw->getBitCount();
      REQUIRE((216) == (bitCount));

      outputStream.close();
      delete bsw;
    }
  }

  void TestRead2() {
    std::ifstream inputStream("BitStream_ReadWriteTest_Case2.bin",
                              std::ifstream::in | std::ifstream::binary);

    if (inputStream.good()) {
      BitStreamReaderT<std::ifstream> bsr(inputStream);

      uint64_t bitCount = 0;
      bool readBool = false;
      uint8_t read8 = 0;
      uint32_t read32 = 0;
      uint64_t read64 = 0;

      bsr.read(readBool);
      REQUIRE((true) == (readBool));

      bitCount = bsr.getBitCount();
      REQUIRE((1) == (bitCount));

      bsr.read(readBool);
      REQUIRE((false) == (readBool));

      bitCount = bsr.getBitCount();
      REQUIRE((2) == (bitCount));

      bsr.read(read8);
      REQUIRE((1) == (read8));

      bitCount = bsr.getBitCount();
      REQUIRE((10) == (bitCount));

      bsr.read(read8);
      REQUIRE((0xFF) == (read8));

      bitCount = bsr.getBitCount();
      REQUIRE((18) == (bitCount));

      bsr.read(read32);
      REQUIRE((1) == (read32));

      bitCount = bsr.getBitCount();
      REQUIRE((50) == (bitCount));

      bsr.read(read32);
      REQUIRE((0xFFFFFFFF) == (read32));

      bitCount = bsr.getBitCount();
      REQUIRE((82) == (bitCount));

      bsr.read(read64);
      REQUIRE((0) == (read64));

      bitCount = bsr.getBitCount();
      REQUIRE((146) == (bitCount));

      bsr.read(read64);
      REQUIRE((0xFFFFFFFFFFFFFFFF) == (read64));

      bitCount = bsr.getBitCount();
      REQUIRE((210) == (bitCount));

      bsr.align();
      bitCount = bsr.getBitCount();
      REQUIRE((216) == (bitCount));

      inputStream.close();
    }
  }

  void TestWrite3() {
    std::ofstream outputStream("BitStream_ReadWriteTest_Case3.bin",
                               std::ofstream::out | std::ifstream::binary);

    if (outputStream.good()) {
      BitStreamWriterT<std::ofstream> *bsw =
          new BitStreamWriterT<std::ofstream>(outputStream);

      int32_t const count = 100;
      uint64_t min = 0x0;
      uint64_t max = 0xFFFFFFFFFFFFFFFF;
      for (int32_t i = 0; i < count; i++) {
        bsw->writeAligned((uint8_t *)&min, 8);
        bsw->writeAligned((uint8_t *)&max, 8);
      }

      uint64_t bitCount = 0;
      bitCount = bsw->getBitCount();
      REQUIRE(static_cast<uint64_t>(count * 128) == bitCount);

      bsw->align();
      bitCount = bsw->getBitCount();
      REQUIRE(static_cast<uint64_t>(count * 128) == bitCount);

      outputStream.close();
      delete bsw;
    }
  }

  void TestRead3() {
    std::ifstream inputStream("BitStream_ReadWriteTest_Case3.bin",
                              std::ifstream::in | std::ifstream::binary);

    if (inputStream.good()) {
      BitStreamReaderT<std::ifstream> bsr(inputStream);

      uint64_t bitCount = 0;
      uint64_t read64 = 0;

      int32_t const count = 100;

      uint64_t const min = 0x0;
      uint64_t const max = 0xFFFFFFFFFFFFFFFF;

      for (int32_t i = 0; i < count; i++) {
        bsr.read(read64);
        REQUIRE((min) == (read64));

        bsr.read(read64);
        REQUIRE((max) == (read64));
      }

      bitCount = bsr.getBitCount();
      REQUIRE(static_cast<uint64_t>(count * 128) == bitCount);

      bsr.align();
      bitCount = bsr.getBitCount();
      REQUIRE(static_cast<uint64_t>(count * 128) == bitCount);

      inputStream.close();
    }
  }
};
} // namespace

TEST_CASE_METHOD(BitStream_ReadWriteTest,
                 "BitStream_ReadWriteTest.BitStream_ReadWriteTest_Case1") {
  TestWrite1();
  TestRead1();

  TestWrite2();
  TestRead2();

  TestWrite3();
  TestRead3();
}
