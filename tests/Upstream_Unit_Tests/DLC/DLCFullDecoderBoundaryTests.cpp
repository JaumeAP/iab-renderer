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

// Decoder tests with hand-built DLC data whose output is derived by hand from
// ST 2098-2: Rice residual values, the lattice-to-direct predictor conversion,
// sub-blocks of a predictor region and the sample count limits.

#include <catch2/catch_test_macros.hpp>
#include "DLC/DLCAudioData.h"
#include "DLC/DLCFullDecoder.h"
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace {

void setPcm(dlc::AudioData &iAd, bool i96, uint8_t iBlock,
            const std::vector<int32_t> &iValues) {
  const uint32_t size = static_cast<uint32_t>(iValues.size());
  if (i96) {
    iAd.initDLCSubBlock96(iBlock, dlc::eCodeType_PCM_CODE_TYPE, size);
  } else {
    iAd.initDLCSubBlock48(iBlock, dlc::eCodeType_PCM_CODE_TYPE, size);
  }
  dlc::ResidualSubBlock *sb =
      i96 ? iAd.getDLCSubBlock96(iBlock) : iAd.getDLCSubBlock48(iBlock);
  int32_t *res = static_cast<dlc::PCMResidualsSubBlock *>(sb)->getResiduals();
  for (size_t i = 0; i < iValues.size(); i++) {
    res[i] = iValues[i];
  }
}

struct RiceValue {
  int32_t quotient;
  int32_t remainder;
  char sign;
};

// The parameter order is part of the existing interface.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void setRice(dlc::AudioData &iAd, bool i96, uint8_t iBlock,
             dlc::uint5_t iRemBits, const std::vector<RiceValue> &iValues) {
  const uint32_t size = static_cast<uint32_t>(iValues.size());
  if (i96) {
    iAd.initDLCSubBlock96(iBlock, dlc::eCodeType_RICE_CODE_TYPE, size);
  } else {
    iAd.initDLCSubBlock48(iBlock, dlc::eCodeType_RICE_CODE_TYPE, size);
  }
  dlc::ResidualSubBlock *sb =
      i96 ? iAd.getDLCSubBlock96(iBlock) : iAd.getDLCSubBlock48(iBlock);
  dlc::RiceResidualsSubBlock *rice =
      static_cast<dlc::RiceResidualsSubBlock *>(sb);
  rice->setRiceRemBits(iRemBits);
  for (size_t i = 0; i < iValues.size(); i++) {
    rice->getResiduals()[i].setQuotient(iValues[i].quotient);
    rice->getResiduals()[i].setRemainder(iValues[i].remainder);
    rice->getResiduals()[i].setSign(iValues[i].sign);
  }
}

// An order 1 predictor whose coefficient K[1] is 0 (the whole K array is
// zeroed). The direct form coefficient is a1 = (0 - 512) * 2048 = -2^20, that
// is -1.0 in Q20, so the synthesis filter is y[n] = x[n] + y[n-1]: a running
// sum of the residuals. The offset coefficient is negative, so a sanitizer
// build of these tests catches a return to shifting it left, which is
// undefined.
void setRunningSumRegion(dlc::PredRegion &iPr, dlc::uint4_t iLength) {
  dlc::uint10_t k[32] = {0};
  iPr.setOrder(1);
  iPr.setRegionLength(iLength);
  iPr.setKCoeff(k);
}

// An AudioData that reports a sample count of its own, as a damaged or
// foreign implementation of the virtual interface may.
class LyingAudioData : public dlc::AudioData {
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
public:
  uint32_t getSampleCount96() const override { return count96_; }
  // Plain data holder with public members.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  uint32_t count96_ = 0;
};

} // namespace

// The value of a Rice residual is sign * (quotient * 2^remBits + remainder).
TEST_CASE("DLCFullDecoderBoundary.RiceResidualValue") {
  dlc::AudioData ad;
  ad.setNumDLCSubBlocks(1);
  setRice(ad, false, 0, 3, {{5, 2, 1}, {5, 2, -1}, {0, 0, 1}, {0, 7, -1}});

  std::vector<int32_t> out(4, 99);
  dlc::FullDecoder d;
  d.decode(out.data(), 4, dlc::eSampleRate_48000, ad);

  // 5 * 8 + 2 = 42; 0 * 8 + 0 = 0; 0 * 8 + 7 = 7.
  REQUIRE(out == std::vector<int32_t>({42, -42, 0, -7}));
}

// A region of two sub-blocks consumes both of them, in order, with the
// predictor state carried across the boundary: y = running sum of x.
TEST_CASE("DLCFullDecoderBoundary.PredictorRegionOfTwoSubBlocks48") {
  dlc::AudioData ad;
  ad.setNumDLCSubBlocks(2);
  setPcm(ad, false, 0, {1, 1});
  setPcm(ad, false, 1, {1, 1});
  ad.setNumPredRegions48(1);
  setRunningSumRegion(ad.getPredRegion48(0), 2);

  std::vector<int32_t> out(4, 99);
  dlc::FullDecoder d;
  d.decode(out.data(), 4, dlc::eSampleRate_48000, ad);

  REQUIRE(out == std::vector<int32_t>({1, 2, 3, 4}));
}

// Same at 96 kHz. The 48 kHz layer is all zero, so the interpolator adds
// nothing and the output is the 96 kHz layer: running sum of eight ones.
TEST_CASE("DLCFullDecoderBoundary.PredictorRegionOfTwoSubBlocks96") {
  dlc::AudioData ad;
  ad.setSampleRate(dlc::eSampleRate_96000);
  ad.setNumDLCSubBlocks(2);
  setPcm(ad, false, 0, {0, 0});
  setPcm(ad, false, 1, {0, 0});
  setPcm(ad, true, 0, {1, 1, 1, 1});
  setPcm(ad, true, 1, {1, 1, 1, 1});
  ad.setNumPredRegions96(1);
  setRunningSumRegion(ad.getPredRegion96(0), 2);

  std::vector<int32_t> out(8, 99);
  dlc::FullDecoder d;
  d.decode(out.data(), 8, dlc::eSampleRate_96000, ad);

  REQUIRE(out == std::vector<int32_t>({1, 2, 3, 4, 5, 6, 7, 8}));
}

// A 96 kHz stream whose 48 kHz layer is one sample too long for the output:
// the layer is written every second sample, so its second sample would land
// on index 2, the first one past the two requested. The decoder must refuse
// before it writes there. The buffer is larger than the count so that the
// write, if it happened, would be visible.
TEST_CASE("DLCFullDecoderBoundary.Layer48ExceedsSampleCountPcm") {
  dlc::AudioData ad;
  ad.setSampleRate(dlc::eSampleRate_96000);
  ad.setNumDLCSubBlocks(1);
  setPcm(ad, false, 0, {7, 7});
  setPcm(ad, true, 0, {0, 0});

  std::vector<int32_t> out(8, 99);
  dlc::FullDecoder d;
  REQUIRE_THROWS_AS(d.decode(out.data(), 2, dlc::eSampleRate_96000, ad),
                    std::runtime_error);
  REQUIRE(out[2] == 99);
}

TEST_CASE("DLCFullDecoderBoundary.Layer48ExceedsSampleCountRice") {
  dlc::AudioData ad;
  ad.setSampleRate(dlc::eSampleRate_96000);
  ad.setNumDLCSubBlocks(1);
  setRice(ad, false, 0, 0, {{7, 0, 1}, {7, 0, 1}});
  setPcm(ad, true, 0, {0, 0});

  std::vector<int32_t> out(8, 99);
  dlc::FullDecoder d;
  REQUIRE_THROWS_AS(d.decode(out.data(), 2, dlc::eSampleRate_96000, ad),
                    std::runtime_error);
  REQUIRE(out[2] == 99);
}

// The 96 kHz sub-blocks must not hold more samples than the output: a
// sub-block of four residuals does not fit the two samples that the data
// reports.
TEST_CASE("DLCFullDecoderBoundary.Layer96ExceedsSampleCountPcm") {
  LyingAudioData ad;
  ad.setSampleRate(dlc::eSampleRate_96000);
  ad.setNumDLCSubBlocks(1);
  setPcm(ad, false, 0, {0});
  setPcm(ad, true, 0, {1, 1, 1, 1});
  ad.count96_ = 2;

  std::vector<int32_t> out(2, 99);
  dlc::FullDecoder d;
  REQUIRE_THROWS_AS(d.decode(out.data(), 2, dlc::eSampleRate_96000, ad),
                    std::runtime_error);
}
