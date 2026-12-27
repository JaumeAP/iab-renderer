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

// The decoder on blocks that are already coded: PCM residuals and no predictor,
// as the minimal encoder of ST 2098-2 Annex B.11 writes them. Until version
// 2.0.0 these tests coded them with the library's own encoder.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#include "DLC/DLCAudioData.h"
#include "DLC/DLCFullDecoder.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace {

// NumDLCSubBlocks and DLCSubBlockSize48 of ST 2098-2 table 30.
struct FrameLayout {
  uint8_t subBlocks;
  uint32_t subBlockSize;
};

// The table is built once at start up from constant data.
// NOLINTNEXTLINE(bugprone-throwing-static-initialization,cert-err58-cpp)
const std::vector<FrameLayout> kLayouts = {{10, 200}, {10, 192}, {8, 200},
                                           {5, 200},  {5, 192},  {4, 200},
                                           {5, 100},  {4, 120},  {4, 100}};

uint32_t FrameSize48(const FrameLayout &iLayout) {
  return iLayout.subBlocks * iLayout.subBlockSize;
}

// One layer: iSamples (24-bit values) as PCM residuals, sub-block by sub-block.
void SetLayer(dlc::AudioData &oData, bool i96, const FrameLayout &iLayout,
              const std::vector<int32_t> &iSamples) {
  uint32_t const size = (i96 ? 2 : 1) * iLayout.subBlockSize;
  REQUIRE(iSamples.size() == static_cast<size_t>(size) * iLayout.subBlocks);
  for (uint8_t i = 0; i < iLayout.subBlocks; i++) {
    if (i96) {
      oData.initDLCSubBlock96(i, dlc::eCodeType_PCM_CODE_TYPE, size);
    } else {
      oData.initDLCSubBlock48(i, dlc::eCodeType_PCM_CODE_TYPE, size);
    }
    dlc::PCMResidualsSubBlock *block =
        dynamic_cast<dlc::PCMResidualsSubBlock *>(
            i96 ? oData.getDLCSubBlock96(i) : oData.getDLCSubBlock48(i));
    REQUIRE(block != nullptr);
    std::copy_n(iSamples.data() + static_cast<size_t>(i) * size, size,
                block->getResiduals());
    block->setBitDepth(24);
  }
}

// A frame of 24-bit audio: the base layer iBase and, when iExtension is not
// empty, the 96 kHz layer.
void Code(dlc::AudioData &oData, const FrameLayout &iLayout,
          const std::vector<int32_t> &iBase,
          const std::vector<int32_t> &iExtension) {
  oData.setShiftBits(8);
  oData.setSampleRate(iExtension.empty() ? dlc::eSampleRate_48000
                                         : dlc::eSampleRate_96000);
  oData.setNumPredRegions48(0);
  oData.setNumPredRegions96(0);
  oData.setNumDLCSubBlocks(iLayout.subBlocks);
  SetLayer(oData, false, iLayout, iBase);
  if (!iExtension.empty()) {
    SetLayer(oData, true, iLayout, iExtension);
  }
}

// The 24-bit values as the decoder gives them, in the 3 MSBs of 32 bits.
std::vector<int32_t> Shifted(std::vector<int32_t> iValues) {
  for (int32_t &value : iValues) {
    value *= 256;
  }
  return iValues;
}

// Ramp sample i, a 24-bit value.
int32_t RampSample(uint32_t i) { return static_cast<int32_t>(i % 64) - 32; }

std::vector<int32_t> Ramp(uint32_t iSize) {
  std::vector<int32_t> samples(iSize);
  for (uint32_t i = 0; i < iSize; i++) {
    samples[i] = RampSample(i);
  }
  return samples;
}

// 24-bit full scale steps, up to the last sample of the frame.
std::vector<int32_t> FullScale(uint32_t iSize) {
  std::vector<int32_t> samples(iSize);
  for (uint32_t i = 0; i < iSize; i++) {
    samples[i] = ((i / 7) % 2 != 0) ? -0x800000 : 0x7FFFFF;
  }
  return samples;
}

} // namespace

TEST_CASE("FullDecoderTest.NoException") {
  dlc::SampleRate const rate =
      GENERATE(dlc::eSampleRate_48000, dlc::eSampleRate_96000);
  uint32_t const size = rate == dlc::eSampleRate_48000 ? 2000 : 4000;
  dlc::AudioData ad;
  Code(ad, kLayouts[0], std::vector<int32_t>(2000, 0),
       std::vector<int32_t>(size == 4000 ? size : 0, 0));
  std::vector<int32_t> out(size);
  dlc::FullDecoder d;

  REQUIRE(d.decode_noexcept(out.data(), size, rate, ad) ==
          dlc::FullDecoder::StatusCode_OK);

  // tests error code return if no sample buffer is provided to the decoder
  REQUIRE(d.decode_noexcept(nullptr, size, rate, ad) ==
          dlc::FullDecoder::StatusCode_FATAL_ERROR);
}

TEST_CASE("FullDecoderTest.IllegalParameters") {
  dlc::SampleRate const rate =
      GENERATE(dlc::eSampleRate_48000, dlc::eSampleRate_96000);
  uint32_t const size = rate == dlc::eSampleRate_48000 ? 2000 : 4000;
  dlc::AudioData ad;
  Code(ad, kLayouts[0], std::vector<int32_t>(2000, 0),
       std::vector<int32_t>(size == 4000 ? size : 0, 0));
  std::vector<int32_t> out(size);
  dlc::FullDecoder d;

  // tests error if insufficient sample buffer is provided to the decoder
  REQUIRE_THROWS_AS(d.decode(out.data(), 0, rate, ad), std::invalid_argument);
  REQUIRE_THROWS_AS(d.decode(out.data(), 1, rate, ad), std::invalid_argument);

  // tests error if no sample buffer is provided to the decoder
  REQUIRE_THROWS_AS(d.decode(nullptr, size, rate, ad), std::invalid_argument);

  // tests error if the samples requested are of the other rate
  dlc::SampleRate const other = rate == dlc::eSampleRate_48000
                                    ? dlc::eSampleRate_96000
                                    : dlc::eSampleRate_48000;
  REQUIRE_THROWS_AS(d.decode(out.data(), size, other, ad),
                    std::invalid_argument);
}

TEST_CASE("FS48FrameSizes/FullDecoderTest.PCM48k") {
  FrameLayout const layout = GENERATE(from_range(kLayouts));
  uint32_t const size = FrameSize48(layout);
  dlc::FullDecoder d;
  for (std::vector<int32_t> const &samples :
       {std::vector<int32_t>(size, 0), Ramp(size), FullScale(size)}) {
    dlc::AudioData ad;
    Code(ad, layout, samples, {});
    std::vector<int32_t> out(size, 1);
    d.decode(out.data(), size, dlc::eSampleRate_48000, ad);
    REQUIRE(out == Shifted(samples));
  }
}

// A silent base layer: the frame is its extension layer.
TEST_CASE("FS48FrameSizes/FullDecoderTest.PCM96k") {
  FrameLayout const layout = GENERATE(from_range(kLayouts));
  uint32_t const size = 2 * FrameSize48(layout);
  dlc::FullDecoder d;
  for (std::vector<int32_t> const &samples :
       {std::vector<int32_t>(size, 0), Ramp(size), FullScale(size)}) {
    dlc::AudioData ad;
    Code(ad, layout, std::vector<int32_t>(size / 2, 0), samples);
    std::vector<int32_t> out(size, 1);
    d.decode(out.data(), size, dlc::eSampleRate_96000, ad);
    REQUIRE(out == Shifted(samples));
  }
}

// The base layer alone: at 48 kHz it is the frame; at 96 kHz each of its
// samples comes out 8 samples of the base layer later (ST 2098-2 B.9), with the
// interpolated ones between them, symmetric about it.
TEST_CASE("FS48FrameSizes/FullDecoderTest.BaseLayer96k") {
  FrameLayout const layout = GENERATE(from_range(kLayouts));
  uint32_t const size = 2 * FrameSize48(layout);
  uint32_t const at = 40;
  std::vector<int32_t> base(size / 2, 0);
  base[at] = 1 << 20;
  dlc::AudioData ad;
  Code(ad, layout, base, std::vector<int32_t>(size, 0));
  dlc::FullDecoder d;

  std::vector<int32_t> low(size / 2, 1);
  d.decode(low.data(), size / 2, dlc::eSampleRate_48000, ad);
  CHECK(low == Shifted(base));

  std::vector<int32_t> out(size, 1);
  d.decode(out.data(), size, dlc::eSampleRate_96000, ad);
  uint32_t const centre = 2 * (at + 8);
  CHECK(out[centre] == (1 << 28));
  int64_t sum = 0;
  for (uint32_t i = 1; i <= 31; i += 2) {
    INFO("tap " << i);
    CHECK(out[centre - i] == out[centre + i]);
    CHECK(out[centre + i + 1] == 0);
    CHECK(out[centre - i - 1] == 0);
    sum += out[centre - i] + static_cast<int64_t>(out[centre + i]);
  }
  // The interpolated samples of a constant signal are that signal, to the
  // precision of the filter's 16-bit coefficients.
  CHECK(sum > (1 << 28) - (1 << 20));
  CHECK(sum < (1 << 28) + (1 << 20));
}
