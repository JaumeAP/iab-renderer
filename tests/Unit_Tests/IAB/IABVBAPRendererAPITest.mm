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

#include <fstream>
#include <iterator>
#include <iomanip>
#include <map>
#include <iostream>
#include <cmath>

#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/VBAPRenderer/VBAPRendererErrors.h"
#include "testcfg.h"
#include "renderer/VBAPRenderer/VBAPRendererDataStructures.h"

#import <XCTest/XCTest.h>
#include <cfloat>
#include <cmath>
#include <cstring>

#if defined(_WIN32) && _MSC_VER >= 1600
#include <codecvt>
#endif

#define TEST_SAMPLE_SIZE 2000

using namespace IABVBAP;
using namespace RenderUtils;

// ************************************************************************************************************
// Create a test fixture for IAB Renderer API tests

// Test fixture: SetUp runs before the test, TearDown after it.
class IABVABPRendererAPITest {
protected:
  // virtual void SetUp() to init variables
  virtual bool SetUp() {
    rendererConfig_ = NULL;
    channelCount_ = 0;
    speakerCount_ = 0;

    audioSamples_ = NULL;
    audioBuffer_ = NULL;
    audioBufferArray_ = NULL;

    rendererConfig_ = RenderUtils::IRendererConfigurationFile::FromBuffer(
        (char *)c51cfg.c_str());
    {
      bool const aOk = static_cast<bool>(rendererConfig_ != NULL);
      XCTAssertTrue(aOk);
      if (!aOk)
        return false;
    };

    const std::vector<RenderUtils::RenderSpeaker> *speakerList;

    {
      auto const aLhs = (kNoRendererConfigurationError);
      auto const aRhs = (rendererConfig_->GetSpeakers(speakerList));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    {
      auto const aLhs = ((*speakerList).size());
      auto const aRhs = (0);
      XCTAssertGreaterThan(aLhs, aRhs);
      if (!(aLhs > aRhs))
        return false;
    };
    speakerCount_ = static_cast<uint32_t>((*speakerList).size());

    {
      auto const aLhs = (kNoRendererConfigurationError);
      auto const aRhs = (rendererConfig_->GetChannelCount(channelCount_));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };

    {
      auto const aLhs = (7);
      auto const aRhs = (speakerCount_);
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    {
      auto const aLhs = (6);
      auto const aRhs = (channelCount_);
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };

    renderer_ = new IABVBAP::VBAPRenderer();
    {
      bool const aOk = static_cast<bool>(renderer_ != NULL);
      XCTAssertTrue(aOk);
      if (!aOk)
        return false;
    };

    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->InitWithConfig(rendererConfig_));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };

    return true;
  }

  // virtual void TearDown() to do any clean-up
  virtual void TearDown() {
    if (rendererConfig_) {
      delete rendererConfig_;
    }

    if (renderer_) {
      delete renderer_;
    }

    delete[] audioSamples_;
    delete[] audioBuffer_;
    delete[] audioBufferArray_;
  }

  virtual bool TestObjectRenderingAPIs() {
    {
      bool const aOk = static_cast<bool>(renderer_ != NULL);
      XCTAssertTrue(aOk);
      if (!aOk)
        return false;
    };

    // uses all defaults
    IABVBAP::vbapRendererObject *object =
        new IABVBAP::vbapRendererObject(channelCount_);
    IABVBAP::vbapRendererExtendedSource *extendedSource =
        new IABVBAP::vbapRendererExtendedSource(speakerCount_, channelCount_);

    // ID
    uint32_t id = 1;

    XCTAssertEqual(kVBAPNoError, object->SetId(id));

    XCTAssertEqual(kVBAPNoError,
                   renderer_->RenderExtendedSource(extendedSource));

    // object contains 0 extended source, expect error
    XCTAssertEqual(kVBAPNoExtendedSourceError, renderer_->RenderObject(object));

    // Add the entended source, as the single on-dome source, to object
    object->extendedSources_.push_back(*extendedSource);

    // With 1 extended source added, expect no error
    XCTAssertEqual(kVBAPNoError, renderer_->RenderObject(object));

    delete object;
    delete extendedSource;

    return true;
  }

  virtual bool TestLFERenderingAPIs() {
    {
      bool const aOk = static_cast<bool>(renderer_ != NULL);
      XCTAssertTrue(aOk);
      if (!aOk)
        return false;
    };

    // uses all defaults
    IABVBAP::vbapRendererLFEChannel *lfeChannel =
        new IABVBAP::vbapRendererLFEChannel(speakerCount_, channelCount_);

    // ID
    uint32_t id = 2;

    XCTAssertEqual(kVBAPNoError, lfeChannel->SetId(id));

    XCTAssertEqual(kVBAPNoError, renderer_->RenderLFEChannel(lfeChannel));

    delete lfeChannel;

    return true;
  }

  // The extended source cache, looked up by the rendering parameters: a source
  // with the parameters of an entry (including -0 for +0) reuses its gains and
  // adds nothing; any other source is rendered and added; Reset empties it;
  // Cleanup drops the entries not touched since the last Cleanup and the lookup
  // no longer finds them.
  virtual bool TestExtendedSourceCache() {
    {
      bool const aOk = static_cast<bool>(renderer_ != NULL);
      XCTAssertTrue(aOk);
      if (!aOk)
        return false;
    };

    IABVBAP::vbapRendererExtendedSource front(speakerCount_, channelCount_);
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs =
          (front.SetPosition(CoreUtils::Vector3(0.0f, 1.0f, 0.0f)));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (front.SetAperture(0.3f));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    IABVBAP::vbapRendererExtendedSource right(speakerCount_, channelCount_);
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs =
          (right.SetPosition(CoreUtils::Vector3(1.0f, 0.0f, 0.0f)));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (right.SetAperture(0.3f));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };

    XCTAssertEqual(0u, renderer_->GetVBAPCacheSize());
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&front));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());
    std::vector<float> const frontSpeakers = front.renderedSpeakerGains_;
    std::vector<float> const frontChannels = front.renderedChannelGains_;

    // The same parameters: reused, nothing added.
    IABVBAP::vbapRendererExtendedSource again = front;
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&again));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());
    XCTAssertEqual(frontSpeakers, again.renderedSpeakerGains_);
    XCTAssertEqual(frontChannels, again.renderedChannelGains_);

    // x of -0: equal to +0 for HasSameRenderingParams, so reused too.
    IABVBAP::vbapRendererExtendedSource negativeZero = front;
    negativeZero.position_.x = -0.0f;
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&negativeZero));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());
    XCTAssertEqual(frontChannels, negativeZero.renderedChannelGains_);

    // Other parameters: rendered and added.
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&right));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(2u, renderer_->GetVBAPCacheSize());
    XCTAssertNotEqual(frontChannels, right.renderedChannelGains_);
    std::vector<float> const rightChannels = right.renderedChannelGains_;

    // Cleanup keeps the touched entries (and clears their flags); a second
    // Cleanup drops right, untouched since.
    renderer_->CleanupPreviouslyRendered();
    XCTAssertEqual(2u, renderer_->GetVBAPCacheSize());
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&again));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(2u, renderer_->GetVBAPCacheSize());
    renderer_->CleanupPreviouslyRendered();
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());

    // front is still found after the erase; right is rendered again.
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&again));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());
    XCTAssertEqual(frontChannels, again.renderedChannelGains_);
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&right));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(2u, renderer_->GetVBAPCacheSize());
    XCTAssertEqual(rightChannels, right.renderedChannelGains_);

    // Reset empties it; front is rendered again, to the same gains.
    renderer_->ResetPreviouslyRendered();
    XCTAssertEqual(0u, renderer_->GetVBAPCacheSize());
    {
      auto const aLhs = (kVBAPNoError);
      auto const aRhs = (renderer_->RenderExtendedSource(&again));
      XCTAssertEqual(aLhs, aRhs);
      if (!(aLhs == aRhs))
        return false;
    };
    XCTAssertEqual(1u, renderer_->GetVBAPCacheSize());
    XCTAssertEqual(frontSpeakers, again.renderedSpeakerGains_);
    XCTAssertEqual(frontChannels, again.renderedChannelGains_);

    return true;
  }

private:
  // Handles to a list of Renderer entities
  IABVBAP::VBAPRenderer *renderer_;
  RenderUtils::IRendererConfiguration *rendererConfig_;

  uint32_t channelCount_;
  uint32_t speakerCount_;

  float *audioSamples_;      // Input samples
  float *audioBuffer_;       // Output samples
  float **audioBufferArray_; // Channel output pointers
};

// Test Object rendering API
class IABVABPRendererAPITest_ObjectAPITest_Test
    : public IABVABPRendererAPITest {
public:
  void TestBody();
  void Run() {
    bool const aSetUp = SetUp();
    if (aSetUp)
      TestBody();
    TearDown();
  }
};
void IABVABPRendererAPITest_ObjectAPITest_Test::TestBody() {
  if (!TestObjectRenderingAPIs())
    return;
}

// Test LFE rendering API
class IABVABPRendererAPITest_LFEAPITest_Test : public IABVABPRendererAPITest {
public:
  void TestBody();
  void Run() {
    bool const aSetUp = SetUp();
    if (aSetUp)
      TestBody();
    TearDown();
  }
};
void IABVABPRendererAPITest_LFEAPITest_Test::TestBody() {
  if (!TestLFERenderingAPIs())
    return;
}

// Test the extended source cache
class IABVABPRendererAPITest_ExtendedSourceCacheTest_Test
    : public IABVABPRendererAPITest {
public:
  void TestBody();
  void Run() {
    bool const aSetUp = SetUp();
    if (aSetUp)
      TestBody();
    TearDown();
  }
};
void IABVABPRendererAPITest_ExtendedSourceCacheTest_Test::TestBody() {
  if (!TestExtendedSourceCache())
    return;
}

@interface IABVBAPRendererAPITest_IABVABPRendererAPITest : XCTestCase
@end
@implementation IABVBAPRendererAPITest_IABVABPRendererAPITest
- (void)test_ObjectAPITest {
  IABVABPRendererAPITest_ObjectAPITest_Test aTest;
  aTest.Run();
}
- (void)test_LFEAPITest {
  IABVABPRendererAPITest_LFEAPITest_Test aTest;
  aTest.Run();
}
- (void)test_ExtendedSourceCacheTest {
  IABVABPRendererAPITest_ExtendedSourceCacheTest_Test aTest;
  aTest.Run();
}
@end
