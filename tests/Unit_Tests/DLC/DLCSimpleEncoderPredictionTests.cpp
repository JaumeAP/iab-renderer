// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// Unit tests for the 96 kHz prediction of dlc::SimpleEncoder. The residual
// coding is lossless whatever the predictor is, so a round trip cannot see a
// broken down-sampler; the size of the residual can: a slow sine at 96 kHz must
// be predicted well from its 48 kHz version, so the sub-block bit depth stays
// far below that of the sine itself.

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include "DLC/DLCAudioData.h"
#include "DLC/DLCSimpleEncoder.h"
#include "selfcheck_format.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

constexpr uint32_t kFrameSize96k = 4000; // 24 fps at 96 kHz
constexpr double kPi = 3.14159265358979323846;

std::vector<int32_t> SineFrame(uint32_t iFirstSample) {
  std::vector<int32_t> samples(kFrameSize96k);
  for (uint32_t i = 0; i < kFrameSize96k; i++) {
    // 1 kHz at 96 kHz, amplitude 2^20 (21 bits with the sign).
    double const phase =
        2.0 * kPi * static_cast<double>(iFirstSample + i) / 96.0;
    samples[i] = static_cast<int32_t>(std::lround(1048576.0 * std::sin(phase)));
  }
  return samples;
}

} // namespace

TEST_CASE("DLCSimpleEncoderPredictionTests: "
          "ASlowSineIsPredictedFromItsDownSampledVersion") {
  dlc::SimpleEncoder encoder;
  dlc::AudioData data;
  encoder.setup(dlc::eSampleRate_96000, dlc::eFrameRate_24);

  // The first frame fills the filter delay line; the second one is in steady
  // state.
  std::vector<int32_t> const first = SineFrame(0);
  std::vector<int32_t> const second = SineFrame(kFrameSize96k);
  encoder.encode(first.data(), kFrameSize96k, dlc::eSampleRate_96000, data);
  encoder.encode(second.data(), kFrameSize96k, dlc::eSampleRate_96000, data);

  // Sub-block 0 still holds the transient of the filter start-up.
  for (uint8_t i = 1; i < data.getNumDLCSubBlocks(); i++) {
    auto const *block =
        static_cast<dlc::PCMResidualsSubBlock *>(data.getDLCSubBlock96(i));
    INFO(SelfcheckFormat("sub-block %u bit depth %u", static_cast<unsigned>(i),
                         static_cast<unsigned>(block->getBitDepth())));
    CHECK((block->getBitDepth()) <= (6));
  }
}
