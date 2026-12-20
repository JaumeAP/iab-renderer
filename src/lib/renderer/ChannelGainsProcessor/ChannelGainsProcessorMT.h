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

/**
 * ChannelGainsProcessorMT.h
 *
 * @file
 */

#ifndef __CHANNELGAINSPROCESSORMT_H__
#define __CHANNELGAINSPROCESSORMT_H__
#include "IABDataTypes.h"
#ifdef MT_RENDERER_ENABLED

#include <cstdint>
#include <vector>

#include "coreutils/VectDSP.h"
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessor.h"

// **************************************************************************
// MT version of gain processor, without internal gain history save/restore
//
// The MT gain processor is a pure gains applicator.
// Caller is responsible for implement gains history save/restore functionality.
//
// Currently, IABRendererMT::RenderIABFrame() and its members are the intended
// clients of this class.
//

namespace IABGAINSPROC {
/**
 *
 * MT Channel gains processor class, for applying channel gains.
 *
 * ChannelGainsProcessorMT class performs the same functions as
 * ChannelGainsProcessor. The MT instance performs channel gain applications
 * without saving/restoring ID-mapped channel gains for cross- frame smoothing
 * processing.
 *
 * Caller is responsible for facilitating saving/restoring ID-mapped channel
 * gains, outside of this class.
 *
 * This change is to sever computation intensive channel gains application to
 * PCM samples, from the need to access frame-wise shared data of gains history,
 * hence minimizing potential critical section lock/unlock.
 *
 */
class ChannelGainsProcessorMT {
public:
  /// Constructor
  ChannelGainsProcessorMT();

  /// Destructor
  ~ChannelGainsProcessorMT();

  /// See ChannelGainsProcessor::SetSampleRateFactor
  void SetSampleRateFactor(uint32_t iSampleRateFactor);

  /**
   * This function is doing nothing. It's intended to overwrite
   * ChannelGainsProcessor::UpdateGainsHistory() behavior.
   *
   */
  void UpdateGainsHistory() {}

  /**
   * This function is doing nothing. It's intended to overwrite
   * ChannelGainsProcessor::ResetGainsHistory() behavior.
   *
   */
  void ResetGainsHistory(void) {}

  /**
   * ApplyChannelGains() is a gain processing function. It does not own any PCM
   * sample memory internally. Instead, it simply applies gains in
   * (iTargetChannelGains) to (*iInputSamples), and store output samples to
   * (**oOutputsamples).
   *
   * Caller must ensure all buffers are properly allocated and set up before
   * calling the API for required gain processing. Caller has the ownership to
   * all buffers prior to, and after calling ApplyChannelGains().
   *
   * - (iObjectID) is the ID of the object for which ApplyChannelGains() is
   * used. For smoothing processing, client must supply previous saved channel
   * gains in ioStartEndGains as the start gains to ramp up (or down) to what is
   * in (iTargetChannelGains).
   *
   * - (ioStartEndGains) carries the start channel gains for iObjectID.
   * ApplyChannelGains() uses it as initial gain values for smoothing processing
   * (ramp up or ramp down) towards what is carried in (iTargetChannelGains).
   *
   * - (iInputSamples) points to the start of input/source asset PCM samples,
   * for 1 object or channel. The number of samples is (iSampleCount).
   *
   * - (iSampleCount) number of samples in each of the input or output buffers.
   *
   * - (oOutputsamples) contains an array of (iOutputChannelCount) pointers.
   * Each points to the start of channel output buffer. There are
   * (iOutputChannelCount) output channels. For each of output channels,
   * (iSampleCount) output samples are generated.
   *
   * - (iChannelCount) number of output channels.
   *
   * - (iInitializeOutputBuffers), when true, buffers pointed from
   * (oOutputsamples) are initialized to 0.0f before gain processing. If false,
   * no initialization is carried out. Gain-processed output samples are
   * accumulated/aggregated/added into existent values in (oOutputsamples)
   * buffers. Basically, this flag controls over-write or accumulate mode to
   * output buffers.
   *
   * - (iTargetChannelGains) contains a set of (iOutputChannelCount) channel
   * gains from VBAP renderer processing the object extent parameters of the
   * current frame or subblocks. If smoothing is disabled, the target gains are
   * applied directly and uniformly to (*iInputSamples) to generate
   *   (iOutputChannelCount) channels of PCM output, each containing
   * (iSampleCount) output samples. If, however, smoothing is enabled, a
   * smoothing ramp-up/down is applied to generate gains from ioStartEndGains to
   * iTargetChannelGains, before generated gains are applied.
   *
   * - (iEnableSmoothing), when true, ApplyChannelGains() applies gains using a
   * smoothing algorithm, from current/start gains in ioStartEndGains input, to
   * target/end gains in (iTargetChannelGains). Gains at the end of
   * (iSampleCount) is saved back in ioStartEndGains as output. Client can save
   *   this output to frame gains history for iObjectID, for smoothing
   * processing in next time segment. When (iEnableSmoothing is false, smoothing
   * is disabled. Channel gains in (iTargetChannelGains) are applied uniformly.
   * A copy of (iTargetChannelGains) is saved in ioStartEndGains as output.
   *   Client can save this output to frame gains history for iObjectID, for
   * smoothing processing in next time segment.
   *
   * @param[in] iObjectID - object ID for which channel gains processing is
   * carried out
   * @param[in] iInputSamples - pointer to input PCM samples
   * @param[in] iSampleCount - number of PCM samples, either input or each of
   * output channel buffers
   * @param[out] oOutputSamples - pointer to an array of pointers, each
   * corresponding to a channel output buffer
   * @param[in] iOutputChannelCount - number of output channels
   * @param[in] iInitializeOutputBuffers - when true, init to "0" on all channel
   * output buffers
   * @param[in] iTargetChannelGains - channels gains to be applied, or target
   * channel gains when smoothing is enabled
   * @param[in] iEnableSmoothing - when true, smoothing is enabled. When false,
   * disabled and iTargetChannelGains is applied uniformly.
   * @return \link gainsProcError \endlink if no errors. Otherwise error
   * condition.
   */
  gainsProcError ApplyChannelGains(
      int32_t iObjectID, IABGAINSPROC::EntityPastChannelGains &ioStartEndGains,
      const float *iInputSamples, uint32_t iSampleCount, float **oOutputSamples,
      uint32_t iChannelCount, bool iInitializeOutputBuffers,
      const std::vector<float> &iTargetChannelGains, bool iEnableSmoothing);

private:
  // *** Private member functions
  // ***

  // VectDSP acceleration engine
  CoreUtils::VectDSPInterface *vectDSP_;

  // 1 for 48 kHz output, 2 for 96 kHz output (see SetSampleRateFactor)
  uint32_t sampleRateFactor_;

  // smoothedGains points to start of working gain buffer. The buffer stores
  // sample-by-sample gains after smoothing processing.
  float *smoothedGains_;

  // gainAppliedSamples points to start of working buffer for storing gain
  // processed sample.
  float *gainAppliedSamples_;
};

} // namespace IABGAINSPROC

#endif // MT_RENDERER_ENABLED

#endif // __CHANNELGAINSPROCESSORMT_H__
