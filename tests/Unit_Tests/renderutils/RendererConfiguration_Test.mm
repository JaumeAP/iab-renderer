/*======================================================================*
    Copyright (c) 2015-2023 DTS, Inc. and its affiliates.

    Redistribution and use in source and binary forms, with or without modification,
    are permitted provided that the following conditions are met:

    1. Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.

    2. Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.

    3. Neither the name of the copyright holder nor the names of its contributors
    may be used to endorse or promote products derived from this software without
    specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
    WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
    DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
    ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
    (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
    LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
    ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
    (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *======================================================================*/

//
// RendererConfiguration_Test.cpp
// Unit Test
//

#import <XCTest/XCTest.h>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <math.h>
#include <stdint.h>

#include "renderutils/RendererConfigurationFile.h"
#include "renderutils/RenderSpeaker.h"
#include "coreutils/CoreDefines.h"
#include "testConfig.h"

using namespace RenderUtils;

namespace
{

    class RendererConfiguration_Test 
    {
    protected:


        // **********************************************
        // RendererConfiguration API tests
        // **********************************************

        bool TestAPIs()
        {
            RenderUtils::IRendererConfiguration *rendererConfig_ = NULL;
            rendererConfig_ = RenderUtils::IRendererConfigurationFile::FromBuffer((char*) IABConfigWith91OHSoundfield.c_str());
            
            { bool const aOk = static_cast<bool>(NULL != rendererConfig_); XCTAssertTrue(aOk); if (!aOk) return false; };
            
            // The following speakers in test configuration are non-VBAP speakers (i.e. not in a in VBAP RenderPatch), expect false
            
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("LFE"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("LSS"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("RSS"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("LRS"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("RRS"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("TSL"));
            XCTAssertEqual(false, rendererConfig_->IsVBAPSpeaker("TSR"));
            
            // The following speakers in test configuration are VBAP speakers (i.e. in a in VBAP RenderPatch), expect true
            
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("L"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("C"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("R"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LRS1"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LRS2"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LSS1"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LSS2"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LSS3"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("LSS4"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("RSS1"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("RSS2"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("RSS3"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("RSS4"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSL1"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSL2"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSL3"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSL4"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSR1"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSR2"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSR3"));
            XCTAssertEqual(true, rendererConfig_->IsVBAPSpeaker("TSR4"));
            
            // TODO Add test for other RendererConfigurationFile class APIs
            
            if (rendererConfig_)
            {
                delete rendererConfig_;
            }

            return true;

        }

    private:
        

    };


    class RendererConfiguration_Test_Test_APIs_Test : public RendererConfiguration_Test { public: void TestBody(); void Run() { TestBody(); } };
void RendererConfiguration_Test_Test_APIs_Test::TestBody()
    {
        if (!TestAPIs()) return;
    }


}

@interface RendererConfiguration_Test_RendererConfiguration_Test : XCTestCase
@end
@implementation RendererConfiguration_Test_RendererConfiguration_Test
- (void)test_Test_APIs { RendererConfiguration_Test_Test_APIs_Test aTest; aTest.Run(); }
@end
