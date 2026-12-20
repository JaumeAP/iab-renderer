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

#include "renderer/ChannelGainsProcessor/ChannelGainsProcessorMT.h"
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessor.h"
#ifdef MT_RENDERER_ENABLED

#include <cstdint>
#include <cstring>
#include <vector>

#include "common/IABConstants.h"

// Platform
#ifdef __APPLE__
#define USE_MAC_ACCELERATE
#endif

#ifdef USE_MAC_ACCELERATE
// clang-tidy maps this to a private platform header instead of the public one.
// NOLINTNEXTLINE(misc-include-cleaner)
#include <Accelerate/Accelerate.h>
#include "coreutils/VectDSPMacAccelerate.h"
#else
#include "coreutils/VectDSP.h"
#endif

// **************************************************************************
// ChannelGainsProcessorMT class implementation
//

namespace IABGAINSPROC {
#ifdef USE_MAC_ACCELERATE
namespace {
// Adds the input times a gain ramp (iFrom to iTo over iRamp samples, then iTo)
// into the output, in one float pass (vDSP_vrampmuladd, then vDSP_vsma): no
// intermediate buffer. Returns the gain of the last sample.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
float RampAndAdd(const float *iInput, float *ioOutput, uint32_t iCount,
                 float iFrom, float iTo, uint32_t iRamp) {
  // NOLINTEND(bugprone-easily-swappable-parameters)
  const uint32_t rampSamples = (iRamp < iCount) ? iRamp : iCount;
  float rampGain = iFrom;
  float const rampStep =
      (iRamp >= 2) ? (iTo - iFrom) / static_cast<float>(iRamp - 1) : 0.0f;

  if (rampSamples > 0) {
    // clang-tidy maps this to a private platform header instead of the public
    // one. NOLINTNEXTLINE(misc-include-cleaner)
    vDSP_vrampmuladd(iInput, 1, &rampGain, &rampStep, ioOutput, 1, rampSamples);
  }
  if (rampSamples < iCount) {
    // clang-tidy maps this to a private platform header instead of the public
    // one. NOLINTNEXTLINE(misc-include-cleaner)
    vDSP_vsma(iInput + rampSamples, 1, &iTo, ioOutput + rampSamples, 1,
              ioOutput + rampSamples, 1, iCount - rampSamples);
  }

  if (rampSamples < iCount) {
    return iTo; // the constant part after the ramp
  }
  if (iRamp < 2) {
    return iFrom; // no ramp: a single sample at iFrom
  }
  if (iRamp == iCount) {
    return iTo; // the ramp ends exactly with the block, at iTo without rounding
  }
  // The block ends inside the ramp (iRamp > iCount)
  return iFrom + static_cast<float>(rampSamples - 1) * rampStep;
}
} // namespace
#endif

// Constructor
ChannelGainsProcessorMT::ChannelGainsProcessorMT() {
  sampleRateFactor_ = 1;
  // Create VectDSP_ acceleration engine object/instance

#ifdef USE_MAC_ACCELERATE
  vectDSP_ = new CoreUtils::VectDSPMacAccelerate(MAX_RAMP_SAMPLES);
#else
  vectDSP_ = new CoreUtils::VectDSP();
#endif

  // Allocation to maximum size in sample (ie. MAX_RAMP_SAMPLES), as designed by
  // algorithm to cover all scenarios of realRampPeriod
  //
  smoothedGains_ = new float[MAX_RAMP_SAMPLES];

  // Allocate buffer for gainAppliedSamples_ for storing gain processed sample.
  // To maximum frame size,
  // SMPTE::ImmersiveAudioBitstream::kIABMaxFrameSampleCount, to accommodate all
  // cases
  gainAppliedSamples_ =
      new float[SMPTE::ImmersiveAudioBitstream::kIABMaxFrameSampleCount];
}

// ChannelGainsProcessorMT::SetSampleRateFactor() implementation
void ChannelGainsProcessorMT::SetSampleRateFactor(uint32_t iSampleRateFactor) {
  sampleRateFactor_ = (iSampleRateFactor == 2) ? 2 : 1;
}

// Destructor
ChannelGainsProcessorMT::~ChannelGainsProcessorMT() {
  delete vectDSP_;
  delete[] smoothedGains_;
  delete[] gainAppliedSamples_;
}

// ChannelGainsProcessorMT::ApplyChannelGainst() implementation
gainsProcError ChannelGainsProcessorMT::ApplyChannelGains(
    int32_t /*iObjectID*/
    ,
    IABGAINSPROC::EntityPastChannelGains &ioStartEndGains,
    const float *iInputSamples, uint32_t iSampleCount, float **oOutputSamples,
    uint32_t iChannelCount, bool iInitializeOutputBuffers,
    const std::vector<float> &iTargetChannelGains, bool iEnableSmoothing) {
  // Check for null pointers, and size of iTargetChannelGains must agree with
  // iChannelCount
  if (!iInputSamples || !oOutputSamples || (iSampleCount == 0) ||
      (iChannelCount == 0) || (iTargetChannelGains.size() != iChannelCount)) {
    return kGainsProcBadArgumentsError;
  }

  // If smoothing is enabled do extra checking
  if (iEnableSmoothing) {
    // size of iCurrentChannelGains must also agree with iChannelCount
    if (ioStartEndGains.channelGains_.size() != iChannelCount) {
      return kGainsProcBadArgumentsError;
    }

    // Compare iCurrentChannelGains with iTargetChannelGains
    // to decide if smoothing is really needed
    //
    // We first assume that smoothing may not be needed...
    iEnableSmoothing = false;

    // PACT-1940: If we don't have channel gains for this
    // entity then don't perform smoothing
    if (ioStartEndGains.gainsValid_) {
      // loop through channel gains - compare start with target values...
      for (uint32_t i = 0; i < iChannelCount; i++) {
        // If difference found, revert back to smoothing
        if (iTargetChannelGains[i] != ioStartEndGains.channelGains_[i]) {
          iEnableSmoothing = true;
          break;
        }
      }
    }
  } else {
    // ioStartEndGains is not expected to be accessed below when
    // iEnableSmoothing == false, but we perform a defensive resizing, just in
    // case it's a placeholder/dummy variable on stack of calling function.
    ioStartEndGains.channelGains_.resize(iChannelCount);

    // Continue execution onward...
  }

  // Check output buffer pointer for each of output channels.
  // Initializing output buffer if requested
  for (uint32_t i = 0; i < iChannelCount; i++) {
    if (!oOutputSamples[i]) {
      return kGainsProcBadArgumentsError;
    }

    // Reset output buffer samples to "0" only if (iInitializeOutputBuffers ==
    // true)
    if (iInitializeOutputBuffers) {
      memset(oOutputSamples[i], 0, sizeof(float) * iSampleCount);
    }
  }

  // Apply channel gains
  //
  if (iEnableSmoothing) // Smoothing enabled
  {
    // Calculate gain changing ramp period, slope, etc.
    // rampPeriod contains an initialized value per iSampleCount
    //
    const uint32_t initRampPeriod =
        (MAX_RAMP_SAMPLES < iSampleCount) ? MAX_RAMP_SAMPLES : iSampleCount;

    // realRampPeriod is the final ramp period value that is created when
    // capping slope. ie gain change rate. By design, slope (rate of gain change
    // per sample period must be capped to reduce transients - the goal of any
    // smoothing algorithm MAX_SLOPE is an empirical design thredshold for 48kHz
    // audio; at 96 kHz output the slope is halved and the ramp doubled
    // (sampleRateFactor_), so a gain change takes the same 10 ms.
    //
    const float maxSlope = MAX_SLOPE / static_cast<float>(sampleRateFactor_);
    const uint32_t rampSamplesAtMaxSlope =
        RAMP_SAMPLE_MAX_SLOPE * sampleRateFactor_;
    uint32_t realRampPeriod = 0;

    float currentGain = 0.0f;
    float targetGain = 0.0f;
    float gainDiff = 0.0f;
    float slope = 1.0f;

    // Calculate ramp rate for each of output channels, based on corresponding
    // gain changes
    for (uint32_t i = 0; i < iChannelCount; i++) {
      currentGain = ioStartEndGains.channelGains_[i]; // current gain value
      targetGain = iTargetChannelGains[i]; // target gain to be reached in
                                           // rampPeriod samples
      gainDiff = targetGain - currentGain; // gain difference covered in
                                           // smoothing ramp init

      // The channel is silent now and stays silent: the ramp, the product and
      // the sum would all be zero, so skip them and the lock (most channels of
      // an object have no gain). The gain state is what they leave.
      if (currentGain == 0.0f && targetGain == 0.0f) {
        ioStartEndGains.touched_ = true;
        ioStartEndGains.gainsValid_ = true;
        continue;
      }

      // Make sure there is no divide by 0
      if (initRampPeriod != 0) {
        slope =
            gainDiff /
            static_cast<float>(
                initRampPeriod); // slope of ramp, ie. gain changes for every
                                 // next sample. (This algorithm implements a
                                 // linear change for linear scale factor.)
      } else {
        return kGainsProcDivisionByZeroError;
      }

      // Check slope against max limit. If it exceeds, cap it at max.
      // Revise ramp period based on set slope value and save it in
      // realRampPeriod
      //
      if (slope > maxSlope) {
        // gain ramp up
        slope = maxSlope;
        realRampPeriod = rampSamplesAtMaxSlope;
      } else if (slope < -maxSlope) {
        // gain ramp down
        slope = -maxSlope;
        realRampPeriod = rampSamplesAtMaxSlope;
      } else if (slope == 0.0) {
        // No ramp needed
        realRampPeriod = 0; // Don't use division if slope is 0. Value "0" means
                            // no ramp is needed.
      } else {
        // initRampPeriod already inside limit - simply use it.
        realRampPeriod = initRampPeriod;
      }

      // At this point, the resulting maximum value of realRampPeriod is
      // MAX_RAMP_SAMPLES, currently 4800 samples. the minimum value is either
      // 1) 1/MAX_SLOPE (which currently corresponds to 480 samples), or
      // 2) = iSampleCount, when (iSampleCount < 1/MAX_SLOPE), or
      // 3) = 0, when (slope == 0.0)
      //

      // create smoothing ramp from slope
      //
      currentGain += slope; // incrementing first gain one step beyond
                            // previously stored gain.

#ifdef USE_MAC_ACCELERATE
      // The ramp, the product and the sum in one pass
      currentGain = RampAndAdd(iInputSamples, oOutputSamples[i], iSampleCount,
                               currentGain, targetGain, realRampPeriod);
#else
      vectDSP_->ramp(
          currentGain, targetGain, smoothedGains_,
          realRampPeriod); // realRampPeriod is between 0 and 4800 samples.

      // adding constant portion after ramp if iSampleCount is longer than
      // realRampPeriod (rarely happens)
      if (realRampPeriod < iSampleCount) {
        vectDSP_->fill(targetGain, smoothedGains_ + realRampPeriod,
                       iSampleCount - realRampPeriod);
      }

      currentGain = smoothedGains_[iSampleCount - 1];

      // Multiply input with smoothedGains ramp, store result in
      // gainAppliedSamples
      vectDSP_->mult(iInputSamples, smoothedGains_, gainAppliedSamples_,
                     iSampleCount);

      // Find address of output samples for channel #[i]
      float *channelOutput = oOutputSamples[i];

      // Add (accumulate) gainAppliedSamples to output samples for channel.
      vectDSP_->add(channelOutput, gainAppliedSamples_, channelOutput,
                    iSampleCount);
#endif

      // Storing gain value that has been reached on channel by end of
      // iSampleCount
      ioStartEndGains.channelGains_[i] = currentGain;
      ioStartEndGains.touched_ = true;
      ioStartEndGains.gainsValid_ = true;
    }
  } else {
    // Smoothing disabled. Apply gains in iTargetChannelGains uniformly

    // Apply gains for each output channels
    for (uint32_t i = 0; i < iChannelCount; i++) {
      // A zero gain adds nothing to the channel: skip the fill, the product and
      // the lock.
      if (iTargetChannelGains[i] == 0.0f) {
        ioStartEndGains.channelGains_[i] = 0.0f;
        ioStartEndGains.touched_ = true;
        ioStartEndGains.gainsValid_ = true;
        continue;
      }

#ifdef USE_MAC_ACCELERATE
      // gain times input added into the output in one pass (vDSP_vsma)
      // clang-tidy maps this to a private platform header instead of the public
      // one. NOLINTNEXTLINE(misc-include-cleaner)
      vDSP_vsma(iInputSamples, 1, &iTargetChannelGains[i], oOutputSamples[i], 1,
                oOutputSamples[i], 1, iSampleCount);
#else
      // Fill smoothedGains array with identical gain value (no smoothing
      // applied here.)
      vectDSP_->fill(iTargetChannelGains[i], smoothedGains_, iSampleCount);

      // Multiply input with smoothedGains, store result in gainAppliedSamples
      vectDSP_->mult(iInputSamples, smoothedGains_, gainAppliedSamples_,
                     iSampleCount);

      // Find address of output samples for channel #[i]
      float *channelOutput = oOutputSamples[i];

      // Add (accumulate) gainAppliedSamples to output samples for channel.
      vectDSP_->add(channelOutput, gainAppliedSamples_, channelOutput,
                    iSampleCount);
#endif

      // Storing gain value that has been reached on channel by end of
      // iSampleCount
      ioStartEndGains.channelGains_[i] = iTargetChannelGains[i];
      ioStartEndGains.touched_ = true;
      ioStartEndGains.gainsValid_ = true;
    }
  }

  return kGainsProcNoError;
}
} // namespace IABGAINSPROC

#endif // MT_RENDERER_ENABLED
