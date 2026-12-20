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
 * IABRendererMT.h
 *
 * @file
 */

#ifndef __IABRENDERERMT_H__
#define __IABRENDERERMT_H__
#include "IABDataTypes.h"
#ifdef MT_RENDERER_ENABLED

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <queue>
#include <pthread.h>

#include "common/IABElements.h"
#include "coreutils/VectDSPInterface.h"
#include "IABRendererAPI.h"
#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/IABInterior/IABInterior.h"
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessor.h"
#include "IABConfigTables.h"
#include "renderer/IABObjectZones/IABObjectZones.h"
#include "renderer/IABDecorrelation/IABDecorrelation.h"
#include "renderer/ChannelGainsProcessor/ChannelGainsProcessorMT.h"
#include "renderer/IABMutex.h"

// **************************************************************************
// MT IABRenderer classes
//

namespace SMPTE {
namespace ImmersiveAudioBitstream {

/**
 * Sub-block sample count for 23.97fps frame rate and 48000Hz sampling rate.
 *
 * For fractional frame rate, number of samples is not equal for each of the
 * sub-blocks. This is unlike other integral frame rates.
 */
static const uint32_t kSubblockSize_23_97FPS_48kHz[8] = {251, 250, 250, 250,
                                                         251, 250, 250, 250};

/**
 * Maximumm number of samples in a subblock. Currently set to maximum subblock
 * size of 96kHz, 23.97fps which has the maximum count out of all sample rate,
 * frame rate combinations.
 */
static const uint32_t kIABMaxSubblockSampleCount = 501;

/**
 * Check if an ObjectDefinition element is activated (available) for rendering.
 * Note, "activated" does not necessarily mean "to be rendered". Other
 * conditions must be met. (See page 28 of published ST2098-2 specification.)
 *
 * @param[in] iIABBedRemap Pointer to an IABObjectDefinition element.
 * @returns bool true if activated, false if not.
 *
 */
bool IsObjectActivatedForRendering(const IABObjectDefinition *iIABObject,
                                   IABUseCaseType iTargetUseCase);

/**
 * Check if a BedDefinition element is activated (available) for rendering.
 * Note, "activated" does not necessarily mean "to be rendered". Other
 * conditions must be met. (See page 25 of published ST2098-2 specification.)
 *
 * @param[in] iIABBedRemap Pointer to an IABBedDefinition element.
 * @returns bool true if activated, false if not.
 *
 */
bool IsBedActivatedForRendering(const IABBedDefinition *iIABBed,
                                IABUseCaseType iTargetUseCase);

/**
 * Check if a BedRemap element is activated (available) for rendering.
 * Generally in the case of BedRemap, "activated" does mean "to be used". This
 * is unlike BedDefinition element which may contain further sub-element.
 *
 * @param[in] iIABBedRemap Pointer to an IABBedRemap element.
 * @returns bool true if activated, false if not.
 *
 */
bool IsBedRemapActivatedForRendering(const IABBedRemap *iIABBedRemap,
                                     IABUseCaseType iTargetUseCase);

/**
 * Checks to see if the sample rate and frame rate combination is supported for
 * rendering.
 *
 * !Important: This is where IABRendererMT support levels are defined for
 * combinations of frame rates and sample rates.
 *
 * @param[in] iFrameRate frame rate of the IAB frame to check..
 * @param[in] iSampleRate sample rate of the IAB frame to check.
 * @returns bool true if supported by IABRendererMT, false means "not
 * supported".
 *
 */
bool IsSupported(IABFrameRateType iFrameRate, IABSampleRateType iSampleRate);

// Typedef map linking channel index of each config file VBAP speaker to its
// position coordinate in the IAB unit cube
typedef std::map<int32_t, CartesianPosInUnitCube> VBAPSpeakerToIABPositionMap;

/**
 * Set of parameters from render-config, that are required in setting up IAB
 * Object SubBlock Renderer
 *
 */
struct ObjectSubBlockRendererParam {

  // The VBAPRender member in object subblock renderer requires full config for
  // initialization
  RenderUtils::IRendererConfiguration *renderConfig_;

  // Number of speakers in the renderer configuration
  uint32_t speakerCount_;

  // Flag to enable/disable cross-frame/subblock sample smoothing processing.
  bool enableSmoothing_;

  // Number of audio output channels according to target config
  IABRenderedOutputChannelCountType numRendererOutputChannels_;
};

/**
 * Set of parameters from render-config, that are required in setting up IAB
 * Object Renderer
 *
 */
struct ObjectRendererParam {

  // Corresponding IAB use case matching soundfield line in the renderer
  // configuration
  IABUseCaseType targetUseCase_;

  // Number of audio output channels according to target config
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Cross-frame gains history.
  std::map<uint32_t, IABGAINSPROC::EntityPastChannelGains>
      *frameEntityGainHistory_;

  // Set of setup params for object subblock renderer.
  ObjectSubBlockRendererParam objectSubBlockRendererParam_;
};

/**
 * Set of parameters from IAB frame to be rendered, that are required in setting
 * up IAB Object Renderer
 *
 */
struct FrameParam {
  // Frame size in sample for current frame
  IABRenderedOutputSampleCountType frameSampleCount_;

  // Frame rate for current IAB frame
  IABFrameRateType frameRate_;

  // Number of object panning subblocks for current frame rate in input IAB
  // Frame, per IAB specification
  uint8_t numPanSubBlocks_;

  // 1 when the output is 48 kHz, 2 when a 96 kHz frame is rendered at 96 kHz
  uint32_t sampleRateFactor_;

  // Internal work pointer for referencing IAB frame to be rendered. Object set
  // and owned by caller to RenderIABFrame().
  const IABFrame *iabFrameToRender_;

  // Pointer to map for frame-wise audio data IDs to asset pointers.
  // Passed from frame renderer to object or bed renderers.
  std::map<IABAudioDataIDType, IABSampleType *>
      *frameAudioDataIDToAssetPointerMap_;
};

/**
 * The pan of one object sub-block, from an IABObjectSubBlock or from an
 * IABFloatPan: the same value types, so both give the same pan.
 */
struct SubBlockPan {
  uint8_t panInfoExists = 1;
  IABGain gain;
  CartesianPosInUnitCube position;
  IABObjectSpread spread;
  IABObjectSnap snap = IABObjectSnap();
  IABObjectZoneGain9 zones = IABObjectZoneGain9();
};

/**
 *
 * IAB Object Subblock Renderer class. For rendering an IAB object sub-block.
 *
 */
class IABObjectSubBlockRenderer {
public:
  // The pan of a sub-block, read from an IAB sub-block or from a float pan
  // (quantised as the IAB values are).
  static void PanOf(const IABObjectSubBlockInterface &iIABObjectSubBlock,
                    SubBlockPan &oPan);
  static void PanOf(const IABFloatPan &iPan, SubBlockPan &oPan);

  // Default Constructor
  IABObjectSubBlockRenderer();

  // Destructor
  ~IABObjectSubBlockRenderer();

  // Passes the sample rate factor to the gain processor
  void SetSampleRateFactor(uint32_t iSampleRateFactor);

  // Set up IABObjectSubBlockRenderer based on "iObjectSubBlockRendererParam".
  // Client must call SetUp() following creation of an IABObjectSubBlockRenderer
  // object.
  //
  iabError SetUp(ObjectSubBlockRendererParam &iObjectSubBlockRendererParam);

  // Get size of cached rendered extent source stored in VBAPRenderer member
  // object.
  //
  uint32_t GetVBAPCacheSize();

  // Clear cached rendered extent source stored in VBAPRenderer member object.
  //
  void ClearVBAPCache();

  // Renders an IAB Object Sub Block(iIABObjectSubBlock) into output channels
  // (ioOutputChannels).
  //
  // Note: Caller retains ownership to (*iIABObjectSubBlock) object after being
  // rendered.
  //
  // Note: Rendered output samples are accumulated (NOT overwritten) to sample
  // buffers pointed to by "oOutputChannels".
  //
  iabError RenderIABObjectSubBlock(
      const IABObjectSubBlockInterface &iIABObjectSubBlock,
      IABGAINSPROC::EntityPastChannelGains &ioChannelGains,
      IABVBAP::vbapRendererObject *iVbapObject, IABSampleType *iAssetSamples,
      IABSampleType **oOutputChannels,
      IABRenderedOutputChannelCountType iOutputChannelCount,
      IABRenderedOutputSampleCountType iOutputSampleBufferCount);

private:
  // *** Private member functions
  // ***

  // Create and initialize map table vbapSpeakerToIABPositionMap_
  iabError
  InitVBAPSpeakerToIABPositionMap(RenderUtils::IRendererConfiguration &iConfig);

  // Finds index of the config file speaker that satisfies the snap criteria
  // 1. Absolute diff between corresponding Speaker position X, Y, Z and object
  // position X, Y, Z all <= snap tolerance AND
  // 2. Speaker closest to the object will be the snap target and its channel
  // index within the config file is returned. A return value of -1 indicates
  // that no speaker satisfies the criteria, i.e. object snap is not activated.
  int32_t FindSnapSpeakerIndex(CartesianPosInUnitCube iObjectPosition,
                               float iSnapTolerance);

  // *** Member variables
  // ***

  // Number of speakers in the renderer configuration
  // ( = numRendererOutputChannels_ + virtual speakers)
  uint32_t speakerCount_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Flag to enable/disable cross-frame/subblock sample smoothing processing.
  //  - Enable/disable as set by render config file "c smooth 1|0" flag, with
  //  default to "enabled".
  //  - No exposed getter/setter API
  bool enableSmoothing_;

  // This map is used for checking if object position is within the snap
  // tolerance.
  VBAPSpeakerToIABPositionMap vbapSpeakerToIABPositionMap_;

  // Pointer to instance of vbap renderer. Object created by, and owned by
  // IABObjectRenderer instance. IABObjectRenderer Destructor must delete object
  // upon instance destruction.
  IABVBAP::VBAPRenderer *vbapRenderer_;

  // Pointer to instance of ChannelGainsProcessorMT. Object created by, and
  // owned by IABObjectRenderer instance. IABObjectRenderer Destructor must
  // delete object upon instance destruction.
  IABGAINSPROC::ChannelGainsProcessorMT *channelGainsProcessor_;

  // Interior extended source to vbap extended source conversion class instance
  IABInterior iabInterior_;

  // Object zone9 control
  IABObjectZone9 *iabObjectZone9_;
};

/**
 *
 * IAB Object Renderer class. For rendering an IAB object.
 *
 */
class IABObjectRenderer {
public:
  // Default Constructor
  IABObjectRenderer(IABMutex &gainsHistoryMutex);

  // Destructor
  ~IABObjectRenderer();

  // Set up IABObjectRenderer based on "iObjectRendererParam".
  // Client must call SetUp() following creation of an IABObjectRenderer object.
  //
  iabError SetUp(ObjectRendererParam &iObjectRendererParam);

  // Get size of cached rendered extent source in subBlockRenderer_ VBAP
  // rendering engine.
  //
  uint32_t GetSubblockVBAPCacheSize();

  // Clear cached rendered extent source in subBlockRenderer_ VBAP rendering
  // engine.
  //
  void ClearSubblockVBAPCache();

  // Set frame parameters to object renderer.
  // Called from frame rendering - once only if unchanged.
  //
  iabError SetFrameParameter(FrameParam &iFrameParam);

  // Renders an IAB Object (iIABObject) into output channels (ioOutputChannels).
  // Note: Caller retains ownership to (*iIABObject) object after being
  // rendered.
  //
  // Note: Rendered output samples are accumulated (NOT overwritten) to sample
  // buffers pointed to by "oOutputChannels".
  //
  iabError
  RenderIABObject(const IABObjectDefinition &iIABObject,
                  IABSampleType **oOutputChannels,
                  IABRenderedOutputChannelCountType iOutputChannelCount,
                  IABRenderedOutputSampleCountType iOutputSampleBufferCount);

private:
  // *** Private member functions
  // ***

  // Reset vbapObject_ to default state
  // This should be called before using it to render a new object
  iabError ResetVBAPObject();

  // *** Member variables
  // ***

  // Object SubBlock renderer
  IABObjectSubBlockRenderer subBlockRenderer_;

  // Corresponding IAB use case matching soundfield line in the renderer
  // configuration
  IABUseCaseType targetUseCase_;

  // Number of audio channels output per config
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Pointer to a vbapRendererObject instance. This is a working data structure
  // when rendering an object. The instance must be reset to the default state
  // with ResetVBAPObject() before it can be used for a new object.
  IABVBAP::vbapRendererObject *vbapObject_;

  // Internal work pointer for referencing parent IAB frame to be rendered.
  // It is NOT owned by Object Renderer. Caller owns it. Ensure we do NOT delete
  // it even after use.
  const IABFrame *iabFrameToRender_;

  // Frame rate for current IAB frame
  IABFrameRateType frameRate_;

  // Number of object panning subblocks for current frame rate in input IAB
  // Frame, per IAB specification
  uint8_t numPanSubBlocks_;

  // Number of audio samples per channel output by the renderer
  IABRenderedOutputSampleCountType frameSampleCount_;

  // Number of samples in each sub-block, per IAB specification.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleCount_[8];

  // Offset to point to start of sub-block samples in the frame sample buffer.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleStartOffset_[8];

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Array of pointers to individual channels in the output buffer block.
  // When rendering an object definition, the renderer works on one subblock at
  // a time and the pointers are updated for each subblock to fill the correct
  // segment of the output frame. When rendering a bed channel as "object", no
  // pointer update is required since the frame is rendered as a single block.
  IABSampleType **outputBufferPointers_;

  // Pointer to map for frame-wise audio data IDs to asset pointers. This is
  // passed in from frame renderer.
  std::map<IABAudioDataIDType, IABSampleType *>
      *frameAudioDataIDToAssetPointerMap_;

  // Object VBAP gain history. It is initialized to the map instance owned by
  // frame renderer. For MT, this is protected by a mutex.
  //
  std::map<uint32_t, IABGAINSPROC::EntityPastChannelGains>
      *frameEntityGainHistory_;

  // Method for finding "start" gains for object ID "iObjectID" from
  // frameEntityGainHistory_. If not found, a start gains of all 0.0f are used.
  iabError GetStartGainsInFrameGainsHistory(
      uint32_t iObjectID, IABGAINSPROC::EntityPastChannelGains &oStartGains);

  // Reference to the gaindHistoryMutex for synchronisation
  IABMutex &gainsHistoryMutex_;
};

/**
 * Set of parameters passed to object rendering worker function.
 *
 */
struct ObjectRendererMTWorkerParam {
  const IABObjectDefinition *iIABObject_; // object to be rendered
  bool toDecorr_; // render into the thread's decorrelation outputs
  IABRenderedOutputChannelCountType iOutputChannelCount_; // number of channels
  IABRenderedOutputSampleCountType
      iOutputSampleBufferCount_; // frame sample count
};

// *** Below for bed

/**
 * Set of parameters from render-config, that are required in setting up IAB Bed
 * Channel Renderer
 *
 */
struct BedChannelRendererParam {

  // Total list including virtual
  const std::vector<RenderUtils::RenderSpeaker> *totalSpeakerList_;

  // Physical speakers to output buffer indices map.
  std::map<std::string, int32_t> *physicalURIedBedSpeakerOutputIndexMap_;

  // Map containing URI'ed speakers to indices in totalSpeakerList_.
  std::map<std::string, int32_t> *totalURIedSpeakerToTotalSpeakerListMap_;

  // This maps speaker index (of totalSpeakerList_) to output buffer index
  std::map<int32_t, int32_t> *speakerIndexToOutputIndexMap_;

  // The VBAPRender (backup) in bed channel renderer requires full config for
  // initialization
  RenderUtils::IRendererConfiguration *renderConfig_;

  // Number of speakers in the renderer configuration
  uint32_t speakerCount_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;
};

/**
 * Set of parameters from render-config, that are required in setting up IAB Bed
 * Remap Renderer
 *
 */
struct BedRemapRendererParam {

  // Total list including virtual
  const std::vector<RenderUtils::RenderSpeaker> *totalSpeakerList_;

  // Physical speakers to output buffer indices map.
  std::map<std::string, int32_t> *physicalURIedBedSpeakerOutputIndexMap_;

  // Map containing URI'ed speakers to indices in totalSpeakerList_.
  std::map<std::string, int32_t> *totalURIedSpeakerToTotalSpeakerListMap_;

  // This maps speaker index (of totalSpeakerList_) to output buffer index
  std::map<int32_t, int32_t> *speakerIndexToOutputIndexMap_;

  // The VBAPRender (backup) in bed remap renderer requires full config for
  // initialization
  RenderUtils::IRendererConfiguration *renderConfig_;

  // Number of speakers in the renderer configuration
  uint32_t speakerCount_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;
};

/**
 * Set of parameters from render-config, that are required in setting up IAB Bed
 * Renderer
 *
 */
struct BedRendererParam {

  // Corresponding IAB use case matching soundfield line in the renderer
  // configuration
  IABUseCaseType targetUseCase_;

  // Number of audio output channels according to target config
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Set of setup params for bed channel renderer.
  BedChannelRendererParam bedChannelRendererParam_;

  // Set of setup params for bed remap renderer.
  BedRemapRendererParam bedRemapRendererParam_;
};

/**
 *
 * IAB Bed Channel Renderer class. For rendering a single channel.
 *
 */
class IABBedChannelRenderer {
public:
  // Default Constructor
  IABBedChannelRenderer();

  // Destructor
  ~IABBedChannelRenderer();

  // Passes the sample rate factor to the gain processor
  void SetSampleRateFactor(uint32_t iSampleRateFactor);

  // Set up IABBedChannelRenderer based on "iBedChannelRendererParam".
  // Client must call SetUp() following creation of an IABBedChannelRenderer
  // object.
  //
  iabError SetUp(BedChannelRendererParam &iBedChannelRendererParam);

  // Clear cached rendered extent source stored in VBAPRenderer member object..
  //
  void ClearVBAPCache();

  // Set container bed metadata ID
  void SetContainerBedID(uint32_t iBedMetaID);

  // Renders an IAB (Bed) Channel (iIABChannel) into output channels
  // (oOutputChannels).
  //
  // When the speaker associated with the bed channel is present (through URI
  // mapping) in the target layout, the bed channel will be sent directly into
  // the output buffer associated with that speaker. Otherwise, the bed channel
  // will be rendered based on nominal spatial coordinates, as a point source.
  // Output may appear in multiple speakers.
  //
  // Note: Caller retains ownership to (*iIABChannel) object after being
  // rendered.
  //
  // Note: Rendered output samples are accumulated (NOT overwritten) to sample
  // buffer pointed to by "oOutputChannel".
  //
  iabError
  RenderIABChannel(const IABChannelInterface &iIABChannel,
                   IABSampleType *iAssetSamples,
                   IABSampleType **oOutputChannels,
                   IABRenderedOutputChannelCountType iOutputChannelCount,
                   IABRenderedOutputSampleCountType iOutputSampleBufferCount);

private:
  // *** Private member functions
  // ***

  // *** Member variables
  // ***

  // Variable holding MetaID of Bed element that contains the channel
  uint32_t containerBedMetaID_;

  // Total list including virtual
  const std::vector<RenderUtils::RenderSpeaker> *totalSpeakerList_;

  // This map lists each PHYSICAL speaker that has a URI (i.e. a bed channel)
  // with its associated position in the output buffer block. Map key is the
  // speaker's URI and map value is the associated position in the output buffer
  // block This map is used to find the associated buffer when rendering a bed
  // channel directly to a mapped physical speaker that is present in the config
  // file. (This map does NOT contain any virtual speakers that have URIs.)
  std::map<std::string, int32_t> *physicalURIedBedSpeakerOutputIndexMap_;

  // This map contains all speakers that have URIs, including virtual speaker.
  std::map<std::string, int32_t> *totalURIedSpeakerToTotalSpeakerListMap_;

  // This maps speaker index (of totalSpeakerList_) to output buffer index
  std::map<int32_t, int32_t> *speakerIndexToOutputIndexMap_;

  // ========
  // Channel renderer also contains a VBAP renderer, as a backup renderer when
  // direct routine (cRE) is not possible (when target config does not contain
  // the matching speaker).

  // Pointer to instance of vbap renderer. Object created by, and owned by
  // IABBedChannelRenderer instance. IABBedChannelRenderer Destructor must
  // delete object upon instance destruction.
  IABVBAP::VBAPRenderer *vbapRenderer_;

  // Pointer to instance of ChannelGainsProcessorMT. Object created by, and
  // owned by IABBedChannelRenderer instance. IABBedChannelRenderer Destructor
  // must delete object upon instance destruction.
  IABGAINSPROC::ChannelGainsProcessorMT *channelGainsProcessor_;

  // Number of speakers in the renderer configuration
  // ( = numRendererOutputChannels_ + virtual speakers)
  uint32_t speakerCount_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Pointer to a vbapRendererObject instance. For non-cRE channel, a vbap
  // object must be constructed to eumulate a bed channel
  IABVBAP::vbapRendererObject *vbapObject_;
};

/**
 *
 * IAB Bed Remap Renderer class. For rendering a bed remap element.
 *
 * Bed remap can only be a sub-element of an IAB bed. Therefore, an
 * instance/object of this class can only exist for bed rendering, eg. as a
 * member of IABBedRenderer class.
 *
 */
class IABBedRemapRenderer {
public:
  // Default Constructor
  IABBedRemapRenderer();

  // Destructor
  ~IABBedRemapRenderer();

  // Set up IABBedRemapRenderer based on "iBedRemapRendererParam".
  // Client must call SetUp() following creation of an IABBedRemapRenderer
  // object.
  //
  iabError SetUp(BedRemapRendererParam &iBedRemapRendererParam);

  // Set frame parameters to bed remap renderer.
  // Called from frame rendering - once only if unchanged.
  //
  iabError SetFrameParameter(FrameParam &iFrameParam);

  // Clear cached rendered extent source stored in VBAPRenderer member object..
  //
  void ClearVBAPCache();

  // Renders an IAB Bed Remap (iIABBedRemap) into output channels
  // (ioOutputChannels).
  //
  // Note: Caller retains ownership to (*iIABChannel) object after being
  // rendered.
  //
  // Note: Rendered output samples are accumulated (NOT overwritten) to sample
  // buffers pointed to by "oOutputChannels".
  //
  iabError
  RenderIABBedRemap(const IABBedRemap &iIABBedRemap,
                    const IABBedDefinition &iParentBed,
                    IABSampleType **oOutputChannels,
                    IABRenderedOutputChannelCountType iOutputChannelCount,
                    IABRenderedOutputSampleCountType iOutputSampleBufferCount);

private:
  // *** Private member functions
  // ***

  // *** Member variables
  // ***

  // Total list including virtual
  const std::vector<RenderUtils::RenderSpeaker> *totalSpeakerList_;

  // This map lists each PHYSICAL speaker that has a URI (i.e. a bed channel)
  // with its associated position in the output buffer block. Map key is the
  // speaker's URI and map value is the associated position in the output buffer
  // block This map is used to find the associated buffer when rendering a bed
  // channel directly to a mapped physical speaker that is present in the config
  // file. (This map does NOT contain any virtual speakers that have URIs.)
  std::map<std::string, int32_t> *physicalURIedBedSpeakerOutputIndexMap_;

  // This map contains all speakers that have URIs, including virtual speaker.
  std::map<std::string, int32_t> *totalURIedSpeakerToTotalSpeakerListMap_;

  // This maps speaker index (of totalSpeakerList_) to output buffer index
  std::map<int32_t, int32_t> *speakerIndexToOutputIndexMap_;

  // ========
  // BedRemap renderer also contains a VBAP renderer, as a backup renderer when
  // a remap destination channel does not find a matching speaker in target
  // config.

  // Pointer to instance of vbap renderer. Object created by, and owned by
  // IABBedRemapRenderer instance. IABBedRemapRenderer Destructor must delete
  // object upon instance destruction.
  IABVBAP::VBAPRenderer *vbapRenderer_;

  // Pointer to instance of ChannelGainsProcessorMT.Object created by, and owned
  // by IABBedRemapRenderer instance. IABBedRemapRenderer Destructor must delete
  // object upon instance destruction.
  IABGAINSPROC::ChannelGainsProcessorMT *channelGainsProcessor_;

  // Number of speakers in the renderer configuration
  // ( = numRendererOutputChannels_ + virtual speakers)
  uint32_t speakerCount_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Pointer to a vbapRendererObject instance. For a destination channel that
  // does not find a matching speaker in target config, a vbap object must be
  // constructed to eumulate the destination channel
  IABVBAP::vbapRendererObject *vbapObject_;

  // Frame rate for current IAB frame
  IABFrameRateType frameRate_;

  // Number of object panning subblocks for current frame rate in input IAB
  // Frame, per IAB specification
  uint8_t numPanSubBlocks_;

  // Number of audio samples per channel output by the renderer
  IABRenderedOutputSampleCountType frameSampleCount_;

  // Number of samples in each sub-block, per IAB specification.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleCount_[8];

  // Offset to point to start of sub-block samples in the frame sample buffer.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleStartOffset_[8];

  // Array of pointers to individual channels in the output buffer block.
  // When rendering an bed remap, the renderer works on one remap subblock at a
  // time and the pointers are updated for each remap subblock to fill the
  // correct segment of the output frame. This is unlike rendering a bed channel
  // as "object", which does not have subblocks, and therefore the entire frame
  // is rendered as a single (albeit large) block.
  IABSampleType **outputBufferPointers_;

  // Pointer to map for frame-wise audio data IDs to asset pointers. This is
  // passed in from frame renderer.
  std::map<IABAudioDataIDType, IABSampleType *>
      *frameAudioDataIDToAssetPointerMap_;
};

/**
 *
 * IAB Bed Renderer class. For rendering an IAB bed.
 *
 */
class IABBedRenderer {
public:
  // Default Constructor
  IABBedRenderer();

  // Destructor
  ~IABBedRenderer();

  // Set up IABBedRenderer based on "iBedRendererParam".
  // Client must call SetUp() following creation of an IABBedRenderer object.
  //
  iabError SetUp(BedRendererParam &iBedRendererParam);

  // Set frame parameters to bed renderer.
  // Called from frame rendering - once only if unchanged.
  //
  iabError SetFrameParameter(FrameParam &iFrameParam);

  // Renders an IAB Bed (iIABBed) into output channels (ioOutputChannels).
  // Note: Caller retains ownership to (*iIABBed) bed after being rendered.
  //
  // Note: Rendered output samples are accumulated (NOT overwritten) to sample
  // buffers pointed to by "oOutputChannels".
  //
  iabError
  RenderIABBed(const IABBedDefinition &iIABBed, IABSampleType **oOutputChannels,
               IABRenderedOutputChannelCountType iOutputChannelCount,
               IABRenderedOutputSampleCountType iOutputSampleBufferCount);

private:
  // *** Member variables
  // ***

  // Bed Channel renderer
  IABBedChannelRenderer channelRenderer_;

  // Bed Remap renderer
  IABBedRemapRenderer remapRenderer_;

  // Corresponding IAB use case matching soundfield line in the renderer
  // configuration
  IABUseCaseType targetUseCase_;

  // Number of audio channels output per config
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Number of audio samples per channel output by the renderer
  IABRenderedOutputSampleCountType frameSampleCount_;

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Pointer to map for frame-wise audio data IDs to asset pointers. This is
  // passed in from frame renderer.
  std::map<IABAudioDataIDType, IABSampleType *>
      *frameAudioDataIDToAssetPointerMap_;
};

/**
 * Set of parameters passed to bed rendering worker function.
 *
 */
struct BedRendererMTWorkerParam {
  const IABBedDefinition *iIABBed_;                       // bed to be rendered
  IABRenderedOutputChannelCountType iOutputChannelCount_; // number of channels
  IABRenderedOutputSampleCountType
      iOutputSampleBufferCount_; // frame sample count
};

// *** Below for asset decoding

/**
 * Set of parameters for setting up asset decoder
 *
 */
struct AssetDecoderParam {

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;
};

/**
 *
 * IAB audio asset decoder class. For decoding IAB DLC or PCM audio data
 * elements.
 *
 */
class IABAudioAssetDecoder {
public:
  // Default Constructor
  IABAudioAssetDecoder();

  // Destructor
  ~IABAudioAssetDecoder();

  // Set up IABAudioAssetDecoder based on "iAssetDecoderParam".
  // Client must call SetUp() following creation of an IABAudioAssetDecoder
  // object.
  //
  iabError SetUp(AssetDecoderParam &iAssetDecoderParam);

  // Set frame parameters to asset decoder.
  // Called from frame rendering - once only if unchanged.
  //
  iabError SetFrameParameter(FrameParam &iFrameParam);

  // Decodes an IAB DLC element into output PCM samples (ioOutputChannels).
  // Note: Caller retains ownership to (*iIABAudioDLC) object after decoding.
  //
  // Note: Output sample buffer "iOutputSampleBuffer" will be overwritten with
  // decoded samples.
  //
  iabError DecodeIABAsset(IABAudioDataDLC *iIABAudioDLC,
                          IABSampleType *iOutputSampleBuffer);

  // Unpack from an IAB PCM element into output PCM samples (ioOutputChannels).
  // (An overloading method to DLC decoding).
  // Note: Caller retains ownership to (*iIABAudioPCM) object after unpacking.
  //
  // Note: Output sample buffer "iOutputSampleBuffer" will be overwritten with
  // unpacked samples.
  //
  iabError DecodeIABAsset(IABAudioDataPCM *iIABAudioPCM,
                          IABSampleType *iOutputSampleBuffer);

private:
  // *** Member variables
  // ***

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Number of asset samples per frame
  IABRenderedOutputSampleCountType frameSampleCount_;
};

/**
 * Set of parameters passed to DLC decoder or PCM unpacker worker function.
 *
 */
struct AssetDecoderMTWorkerParam {
  IABAudioDataDLC
      *iIABAudioDLC_; // DLC element to be decoded (either this, or PCM below)
  IABAudioDataPCM
      *iIABAudioPCM_; // PCM element to be unpacked (either this, or DLC above)
  IABSampleType *iOutputSampleBuffer; // output sample buffer
};

/**
 * Struct for job parameters in queue.
 *
 */
struct QueueJobParam {
  IABElementIDType elementType_; // Indicate which of the 4 types of element are
                                 // being worked on
  ObjectRendererMTWorkerParam
      objectRenderParam_;                   // parameters for object rendering
  BedRendererMTWorkerParam bedRenderParam_; // parameters for bed rendering
  AssetDecoderMTWorkerParam assetDecodeParam_; // parameters for asset decoding
  uint64_t frame_; // frame number of an object or bed job
};

class IABRendererMT; // forward declaration

/**
 * The outputs of one worker thread: a normal set and a set for the objects
 * routed to decorrelation. The thread renders into them, and the frame thread
 * adds them into the frame's in thread order. The thread clears them itself on
 * its first job of a later frame, once the frame thread has added them.
 */
struct ThreadOutputs {
  IABSampleType **output_; // normal output channels
  IABSampleType **decorr_; // decorrelation output channels
  std::size_t samples_;    // samples of one set of outputs
  bool wroteOutput_,
      wroteDecorr_;      // set by the thread, read by the frame thread
  uint64_t workedFrame_; // last frame the thread rendered; frames count from 1

  // Called by the thread before its first object or bed job of "frame": clears
  // what it rendered in an earlier frame.
  void BeginFrame(uint64_t frame) {
    if (workedFrame_ == frame) {
      return;
    }
    if (wroteOutput_) {
      memset(output_[0], 0, sizeof(IABSampleType) * samples_);
    }
    if (wroteDecorr_) {
      memset(decorr_[0], 0, sizeof(IABSampleType) * samples_);
    }
    wroteOutput_ = false;
    wroteDecorr_ = false;
    workedFrame_ = frame;
  }

  // Called by the thread when it is about to render into the normal or the
  // decorrelation set.
  void MarkWritten(bool toDecorr) {
    (toDecorr ? wroteDecorr_ : wroteOutput_) = true;
  }

  // Called by the frame thread after "frame" is rendered: adds what the thread
  // wrote into the frame's outputs.
  void AddInto(uint64_t frame, CoreUtils::VectDSPInterface &iVectDSP,
               IABSampleType **oOutputChannels, IABSampleType **oDecorrChannels,
               uint32_t iChannelCount, long iSampleCount) const {
    if (workedFrame_ != frame) {
      return; // no job of this frame: the outputs are from an earlier frame
    }
    for (uint32_t c = 0; c < iChannelCount; c++) {
      if (wroteOutput_) {
        iVectDSP.add(oOutputChannels[c], output_[c], oOutputChannels[c],
                     iSampleCount);
      }
      if (wroteDecorr_) {
        iVectDSP.add(oDecorrChannels[c], decorr_[c], oDecorrChannels[c],
                     iSampleCount);
      }
    }
  }
};

/**
 * Struct for passing parameters to thread worker function (mainly
 * initialization which include set up pointer to queue, setting up processing
 * engines for each thread).
 *
 */
struct ThreadWorkerFunctionParam {
  IABRendererMT *rendererMT_; // pointer to the multi-threaded renderer
  uint32_t threadIndex_;      // selects the thread's own job queue
  IABObjectRenderer
      *threadObjectRenderer_; // pointer to object renderer instance for thread
  IABBedRenderer
      *threadBedRenderer_; // pointer to bed renderer instance for thread
  IABAudioAssetDecoder
      *threadAssetDecoder_; // pointer to asset decoder instance for thread
  // The thread's own outputs (normal, and for the objects routed to
  // decorrelation): the frame thread adds them into the frame's in thread
  // order.
  ThreadOutputs threadOutputs_;
};

/**
 *
 * IAB Renderer class to render an immersive audio bitstream.
 *
 */
class IABRendererMT : public IABRendererMTInterface {
public:
  // Constructor
  IABRendererMT(RenderUtils::IRendererConfiguration &iConfig,
                uint32_t iThreadPoolSize, bool iRender96kTo48k = true);

  // Destructor
  ~IABRendererMT();

  // Returns the number of audio channels output by the renderer.
  IABRenderedOutputChannelCountType GetOutputChannelCount() const;

  // Returns maximum number of audio samples per channel output by the renderer.
  IABRenderedOutputSampleCountType GetMaxOutputSampleCount() const;

  // Returns number of cores in host PC.
  //
  uint32_t GetProcessorCoreNumber();

  // Renders an IAB frame (iIABFrame) into output channels (oOutputChannels).
  //
  // Note: Caller retains ownership to (*iIABFrame) object after being rendered.
  //
  // Note: Buffer initialization to "0" is carried out by function to all sample
  // buffers pointed to by "oOutputChannels" array of pointers.
  //
  iabError
  RenderIABFrame(const IABFrameInterface &iIABFrame,
                 IABSampleType **oOutputChannels,
                 IABRenderedOutputChannelCountType iOutputChannelCount,
                 IABRenderedOutputSampleCountType iOutputSampleBufferCount);

  // Returns the shared queue of asset jobs (see renderJobQueue_)
  std::queue<QueueJobParam> *jobQueue() { return &renderJobQueue_; }

  // Returns the object and bed job queue of one thread (see threadJobQueues_)
  std::queue<QueueJobParam> *threadJobQueue(uint32_t iThread) {
    return &threadJobQueues_[iThread];
  }

  // Accessors to synchronisation entities for the
  // worker thread
  void lockJobQueueMutex() { jobQueueMutex.lock(); }
  void unlockJobQueueMutex() { jobQueueMutex.unlock(); }
  void waitForJobQueueEntries() { jobQueueHasEntries.wait(jobQueueMutex); }

  // Decrement jobCount, sets the error code from the completed job
  // !Important to do this at the end of job completion, not before, so that
  // signal to main thread can be sent at the right time for MT.
  void decrementJobCount(iabError errorCode);

  // True if renderer should terminate
  bool doTerminate() const { return doTerminate_; }

private:
  // Set up IABRendererMT based on "iConfig"
  //
  void SetUp(RenderUtils::IRendererConfiguration &iConfig);

  // *** Member variables

  // Flag to enable/disable 96k IAB stream rendering to 48k output.
  bool render96kTo48k_;

  // Flag to enable/disable cross-frame/subblock sample smoothing processing.
  //  - Enable/disable as set by render config file "c smooth 1|0" flag, with
  //  default to "enabled".
  //  - No exposed getter/setter API
  bool enableSmoothing_;

  // Flag to enable/disable decorrelation as defined in IAB stream.
  // At v1.1, this impacts object decorrelation only
  //  - Enable/disable as set by render config file "c decorr 1|0" flag, with
  //  default to "enabled".
  //  - No exposed getter/setter API
  bool enableDecorrelation_;

  // Number of audio channels output by the renderer
  IABRenderedOutputChannelCountType numRendererOutputChannels_;

  // Speaker data structures from the renderer configuration
  // Physical
  const std::vector<RenderUtils::RenderSpeaker> *physicalSpeakerList_;

  // Total list including virtual
  const std::vector<RenderUtils::RenderSpeaker> *totalSpeakerList_;

  // Soundfield line in the renderer configuration
  std::string targetSoundfield_;

  // Corresponding IAB use case matching soundfield line in the renderer
  // configuration
  IABUseCaseType targetUseCase_;

  // Number of speakers in the renderer configuration
  uint32_t speakerCount_;

  // Frame rate for current IAB frame
  IABFrameRateType frameRate_;

  // Sample rate for current IAB frame
  IABSampleRateType sampleRate_;

  // Number of samples in frame, for current frame rate in input IAB Frame, per
  // IAB specification
  IABRenderedOutputSampleCountType frameSampleCount_;

  // Number of object panning subblocks for current frame rate in input IAB
  // Frame, per IAB specification
  uint8_t numPanSubBlocks_;

  // Number of samples in each sub-block, per IAB specification.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleCount_[8];

  // Offset to point to start of sub-block samples in the frame sample buffer.
  // 8 is maximum possible number of sub-blocks per specification.
  uint32_t subBlockSampleStartOffset_[8];

  // Internal work pointer for referencing IAB frame to be rendered. Object set
  // and owned by caller to RenderIABFrame().
  const IABFrame *iabFrameToRender_;

  // This map lists each PHYSICAL speaker that has a URI (i.e. a bed channel)
  // with its associated position in the output buffer block. Map key is the
  // speaker's URI and map value is the associated position in the output buffer
  // block This map is used to find the associated buffer when rendering a bed
  // channel directly to a mapped physical speaker that is present in the config
  // file. (This map does NOT contain any virtual speakers that have URIs.)
  std::map<std::string, int32_t> physicalURIedBedSpeakerOutputIndexMap_;

  // This map contains all speakers that have URIs, including virtual speaker.
  std::map<std::string, int32_t> totalURIedSpeakerToTotalSpeakerListMap_;

  // This maps speaker index (of totalSpeakerList_) to output buffer index
  std::map<int32_t, int32_t> speakerIndexToOutputIndexMap_;

  // Map linking channel index of each config file VBAP speaker to its position
  // coordinate in the IAB unit cube
  // This map is used for checking if object position is within the snap
  // tolerance.
  std::map<int32_t, CartesianPosInUnitCube> vbapSpeakerChannelIABPositionMap_;

  // *** Add support for object decorrelation in binary ON/OFF mode.
  //

  // IAB decorrelators. Object decorr at v1.1.
  IABDecorrelation *iabDecorrelation_;

  // Flag to indicate if iabDecorrelation_ is in reset state.
  bool decorrelationInReset_;

  // Counter for managing decorr tailing off period (hysteresis) from
  // consecutive frames that contain objects with decorr == ON. For any frames
  // with decorrTailingFramesCount_ > 0, decorrelation processing is carried out
  // after rendering all objects inside RenderIABFrame(), as a post-normal-
  // rendering step. If decorrTailingFramesCount_ == 0, no decorr processing is
  // needed. The decorr processing tailing period (number of frames) can be
  // controlled by applying a suitable positive integer so as to gracefully
  // tailing off "samples" from decorr APFs' internal delay lines.
  int32_t decorrTailingFramesCount_;

  // PCM buffers for holding rendered output samples needing decorrelation
  // processing. These are added to total frame rendered output as last step
  // before returning to caller.
  //

  // Work buffer for holding rendered output sample that need further
  // decorrelation processing. This buffer block contains all rendered output
  // channels for decorr, arranged in a channel by channel basis, i.e.
  // non-interleaving. Note: Channel order is based on target configuration
  // iConfig, with which the IABRendererMT instance is created.
  //
  IABSampleType *decorrOutputBuffer_;

  // Array of output buffer pointers. Each pointer points to the start of a
  // rendered output channel that is to be decorrelated.
  IABSampleType **decorrOutputChannelPointers_;

  // VectDSP acceleration engine for summing up C output with D output
  CoreUtils::VectDSPInterface *vectDSP_;

  // *** Variables to support IABRenderMT internal multi-threading
  //

  // PCM buffers for holding decoded audio assets from DLC/PCM.
  //
  IABSampleType *assetSampleBuffer_;

  // Array of asset sample buffer pointers. Each pointer points to the start of
  // an audio asset.
  IABSampleType **assetSampleBufferPointers_;

  // Maps an audio data ID to its decoded asset pointer.
  std::map<IABAudioDataIDType, IABSampleType *>
      frameAudioDataIDToAssetPointerMap_;

  // Object VBAP gain history. Used to support preceding object channel gains,
  // per object ID, to support smoothing processing (when enabled). Owned by
  // this class. Can be accessed by member object renderers. Mutex protected.
  //
  std::map<uint32_t, IABGAINSPROC::EntityPastChannelGains>
      frameEntityGainHistory_;

  // Private method for updating gains history frameEntityGainHistory_ for
  // smoothing. Specifically, it deletes unused entries in gains history and
  // retains used entries.
  void UpdateFrameGainsHistory();

  // Reset gains history frameEntityGainHistory_ to empty.
  void ResetFrameGainsHistory();

  // **************************************************

  // *** MT IABRenderer shared job queue: the audio data elements (assets) of
  // each frame. DLC and PCM can be simultaneous if necessary (but practically
  // only one type). Asset decoding must be complete before adding objects and
  // beds to threadJobQueues_. Any thread takes the next asset job.
  std::queue<QueueJobParam> renderJobQueue_;

  // The object and bed jobs, one queue per thread, guarded by jobQueueMutex.
  // The jobs of a frame go to the threads in turn, in frame order, so which
  // thread renders which element does not depend on scheduling: each thread
  // adds into its own outputs and the frame thread adds those in thread order,
  // so renders of the same pool size are bit identical.
  std::vector<std::queue<QueueJobParam>> threadJobQueues_;

  // Queues jobParameterCarrier_ as the next object or bed job, in turn. Call
  // with jobQueueMutex locked.
  void pushThreadJob();

  // The number of object and bed jobs queued. Call with jobQueueMutex locked.
  std::size_t threadJobCount() const;

  // Job param carrier. "elementType_" member serves as the most important "key"
  // that determines which processing job the MTRenderThreadWorker will carry
  // out. (It never own any deep memories, but only as messenger.)
  QueueJobParam jobParameterCarrier_;

  // Parameters for setting up threads
  std::vector<ThreadWorkerFunctionParam *> threadFunctionParameters_;

  // Maximum number of threads to use. Default to 4 but can be set during
  // IABRendererMT instance set up.
  uint32_t threadPoolSize_;

  // Pool of threads, containing threadPoolSize_ of thread IDs.
  std::vector<pthread_t> threads_;

  // Pool of asset decoders. Each thread has its own asset decoder for maximum
  // confinement.
  std::vector<IABAudioAssetDecoder *> iabAssetDecoders_;

  // Same number of struct instances to carry parameters to pass to object
  // worker function.
  std::vector<AssetDecoderMTWorkerParam *> assetWorkerParams_;

  // Pool of object renderers. Each thread has its own object renderer for
  // maximum confinement.
  std::vector<IABObjectRenderer *> iabObjectRenderers_;

  // Same number of struct instances to carry parameters to pass to asset decode
  // worker function.
  std::vector<ObjectRendererMTWorkerParam *> objectWorkerParams_;

  // Pool of bed renderers. Each thread has its own bed renderer for maximum
  // confinement.
  std::vector<IABBedRenderer *> iabBedRenderers_;

  // Same number of struct instances to carry parameters to pass to bed worker
  // function.
  std::vector<BedRendererMTWorkerParam *> bedWorkerParams_;

  // Renderer and all of its threads should terminate
  bool doTerminate_;

  // Records the error code if any threaded job returns an error
  //
  // This will only be written/read when jobCountMutex is locked
  iabError errorCode_;

  // Records warnings if any threaded job returns a warning
  //
  // This is only written when jobCountMutex is locked or no threads are running
  // This is only read when no threads are running
  iabError warningCode_;

  // Thread synchronisation entities

  // Per thread, a normal and a decorrelation set of outputs (threadOutput_ and
  // threadDecorrOutput_ point into them): numRendererOutputChannels_ channels
  // of kIABMaxFrameSampleCount each.
  std::vector<IABSampleType> threadOutputBuffer_;
  std::vector<IABSampleType *> threadOutputPointers_;

  // Frames rendered so far; the object and bed jobs of a frame carry it.
  uint64_t frameIndex_;

  // Mutex for accessing cross-frame gains cache.
  IABMutex gainsHistoryMutex;

  // Mutex for accessing job queue.
  IABMutex jobQueueMutex;

  // Condition variable for job queue.
  // jobQueueHasEntries flags entries are present in queue. This is a signal
  // sent from main thread to all worker threads ie. in broadcast mode
  IABMutex::IABCondition jobQueueHasEntries;

  // As the actual decoding, rendering job processing is done in thread worker
  // outside the "jobQueueMutex" lock, need another mechanism to check and
  // confirm the completion of actual work. Here, a "global" job count is used
  // (an programming exception in a way). This is accompanied with its own mutex
  // and condition variable for maximum efficientcy.
  int32_t jobCount;

  // Mutex for accessing jobCount.
  IABMutex jobCountMutex;

  // Condition variable for signal actual completion of batch of jobs in queue.
  // This is a signal sent from worker threads back to main. (in single signal
  // mode)
  IABMutex::IABCondition jobCompletion;
};

} // namespace ImmersiveAudioBitstream
} // namespace SMPTE

#endif // MT_RENDERER_ENABLED

#endif // __IABRENDERERMT_H__
