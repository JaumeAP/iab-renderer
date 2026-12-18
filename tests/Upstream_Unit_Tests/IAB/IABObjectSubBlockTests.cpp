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

#include <catch2/catch_test_macros.hpp>
#include "IABDataTypes.h"
#include "IABElementsAPI.h"
#include "IABErrors.h"
#include "common/IABElements.h"
#include "common/IABConstants.h"
#include <cstdint>
#include <cstddef>
#include <cmath>
#include <sstream>

using namespace SMPTE::ImmersiveAudioBitstream;

namespace {

// IABObjectSubBlock tests:
// 1. Test setters and getter APIs
// 2. Test Serialize() into a stream (packed buffer)
// 3. Test DeSerialize() from the stream (packed buffer)
// 4. Verify de-serialized object subBlock contents

class IABObjectSubBlock_Test {
public:
  IABObjectSubBlock_Test() { SetUp(); }

protected:
  // Set up test variables and configuration
  void SetUp() {
    // These members will be changed per test case
    panInfoExists_ = 1;
    objectGain_.setIABGain(0.5f);
    objectPosition_.setIABObjectPosition(0.1f, 0.2f, 0.3f);

    // objectSnapPresent_ = 1, objectSnapTolExists_ = 1, objectSnapTolerance_ is
    // unsigned 12-bit, set to maximum value
    objectSnap_.objectSnapPresent_ = 1;
    objectSnap_.objectSnapTolExists_ = 0;
    objectSnap_.objectSnapTolerance_ = 0xFFF;

    zoneGain_.objectZoneControl_ = 1;

    // Set prefix to gain in stream. Set gain to different values
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      zoneGain_.zoneGains_[i].setIABZoneGain(0.1f * static_cast<float>(i));
    }

    objectSpread_.setIABObjectSpread(kIABSpreadMode_HighResolution_3D, 0.1f,
                                     0.2f, 0.3f);
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_DecorCoeffInStream;
    objectDecorCoef_.decorCoef_ = 0x40; // A random non-zero test value
  }

  // **********************************************

  // Setters and getters API tests

  // **********************************************

  void TestSetterGetterAPIs() {
    IABObjectSubBlockInterface *objectSubBlockInterface;
    objectSubBlockInterface = IABObjectSubBlockInterface::Create();
    REQUIRE((NULL != objectSubBlockInterface));

    // Test pan info exists
    uint1_t panInfoExists;
    objectSubBlockInterface->GetPanInfoExists(panInfoExists);
    CHECK((panInfoExists) == (0));

    CHECK((objectSubBlockInterface->SetPanInfoExists(1)) == (kIABNoError));
    objectSubBlockInterface->GetPanInfoExists(panInfoExists);
    CHECK((panInfoExists) == (1));

    // Test object gain, gain range [0.0f, 1.0f] map to [0x3FF, 0]
    IABGain objectGain, objectGainGet;

    // Default
    objectSubBlockInterface->GetObjectGain(objectGainGet);
    CHECK((objectGainGet.getIABGain()) == (1.0f));
    CHECK((objectGainGet.getIABGainPrefix()) == (kIABGainPrefix_Unity));
    CHECK((objectGainGet.getIABGainInStreamValue()) == (0));

    objectGain.setIABGain(0.0f);
    CHECK((objectSubBlockInterface->SetObjectGain(objectGain)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectGain(objectGainGet);
    CHECK((objectGainGet.getIABGain()) == (0.0f));
    CHECK((objectGainGet.getIABGainPrefix()) == (kIABGainPrefix_Silence));
    CHECK((objectGainGet.getIABGainInStreamValue()) == (0x3FF));

    objectGain.setIABGain(1.0f);
    CHECK((objectSubBlockInterface->SetObjectGain(objectGain)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectGain(objectGainGet);
    CHECK((objectGainGet.getIABGain()) == (1.0f));
    CHECK((objectGainGet.getIABGainPrefix()) == (kIABGainPrefix_Unity));
    CHECK((objectGainGet.getIABGainInStreamValue()) == (0));

    objectGain.setIABGain(0.5f);
    CHECK((objectSubBlockInterface->SetObjectGain(objectGain)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectGain(objectGainGet);
    CHECK((objectGainGet.getIABGain()) == (0.5f));
    CHECK((objectGainGet.getIABGainPrefix()) == (kIABGainPrefix_InStream));
    CHECK((objectGainGet.getIABGainInStreamValue()) ==
          (64)); // gain in stream code for 0.5f

    CHECK((objectGain.setIABGain(1.1f)) == (kIABBadArgumentsError));
    CHECK((objectGain.setIABGain(-0.1f)) == (kIABBadArgumentsError));

    // Test object position
    CartesianPosInUnitCube objectPositionUC;
    float posX, posY, posZ;

    // Invalid range, < 0.0f
    CHECK((objectPositionUC.setIABObjectPosition(-0.1f, -0.1f, -0.1f)) ==
          (kIABBadArgumentsError));

    // Invalid range, > 1.0f
    CHECK((objectPositionUC.setIABObjectPosition(1.1f, 1.1f, 1.1f)) ==
          (kIABBadArgumentsError));

    // Valid range check, different value
    CHECK((objectPositionUC.setIABObjectPosition(0.1f, 0.2f, 0.3f)) ==
          (kIABNoError));
    CHECK((objectSubBlockInterface->SetObjectPositionFromUnitCube(
              objectPositionUC)) == (kIABNoError));
    objectSubBlockInterface->GetObjectPositionToUnitCube(objectPositionUC);
    objectPositionUC.getIABObjectPosition(posX, posY, posZ);
    CHECK((posX) == (0.1f));
    CHECK((posY) == (0.2f));
    CHECK((posZ) == (0.3f));

    CHECK((objectPositionUC.getStreamPosX()) == (36044)); // code value for 0.1f
    CHECK((objectPositionUC.getStreamPosY()) == (39321)); // code value for 0.2f
    CHECK((objectPositionUC.getStreamPosZ()) == (19661)); // code value for 0.3f

    CHECK((objectPositionUC.setIABObjectPosition(1.0f, 1.0f, 1.0f)) ==
          (kIABNoError));
    CHECK((objectSubBlockInterface->SetObjectPositionFromUnitCube(
              objectPositionUC)) == (kIABNoError));
    objectSubBlockInterface->GetObjectPositionToUnitCube(objectPositionUC);
    objectPositionUC.getIABObjectPosition(posX, posY, posZ);
    CHECK((objectPositionUC.getStreamPosX()) == (65535));
    CHECK((objectPositionUC.getStreamPosY()) == (65535));
    CHECK((objectPositionUC.getStreamPosZ()) == (65535));

    // Decoding stream values: z is coded with 65535 steps, so code 65535 is the
    // ceiling, z = 1.0f
    CHECK((objectPositionUC.setIABObjectPosition(
              static_cast<uint16_t>(65535), static_cast<uint16_t>(65535),
              static_cast<uint16_t>(65535))) == (kIABNoError));
    objectPositionUC.getIABObjectPosition(posX, posY, posZ);
    CHECK((posX) == (1.0f));
    CHECK((posY) == (1.0f));
    CHECK((posZ) == (1.0f));

    // Test object snap
    IABObjectSnap objectSnap;
    objectSubBlockInterface->GetObjectSnap(objectSnap);
    CHECK((objectSnap.objectSnapPresent_) == (0));
    CHECK((objectSnap.objectSnapTolExists_) == (0));
    // Default tolerance, as the parser sets it
    // (kIABDefaultObjectSnapTolerance).
    CHECK((objectSnap.objectSnapTolerance_) == (4095));
    CHECK((objectSnap.reservedBit_) == (0));

    // objectSnapPresent_ = 1, objectSnapTolExists_ = 0, expect
    // objectSnapTolerance_ to reset to IAB DEFAULT_OBJ_SNAP_TOL, which is zero
    // reserved bit should always be zero
    objectSnap.objectSnapPresent_ = 1;
    objectSnap.objectSnapTolExists_ = 0;
    objectSnap.objectSnapTolerance_ = 1;
    objectSnap.reservedBit_ = 1;
    CHECK((objectSubBlockInterface->SetObjectSnap(objectSnap)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSnap(objectSnap);
    CHECK((objectSnap.objectSnapPresent_) == (1));
    CHECK((objectSnap.objectSnapTolExists_) == (0));
    CHECK((objectSnap.objectSnapTolerance_) == (0));
    CHECK((objectSnap.reservedBit_) == (0));

    // objectSnapPresent_ = 1, objectSnapTolExists_ = 1, objectSnapTolerance_ is
    // unsigned 12-bit, set to maximum value reserved bit should always be zero
    objectSnap.objectSnapPresent_ = 1;
    objectSnap.objectSnapTolExists_ = 1;
    objectSnap.objectSnapTolerance_ = 0xFFF;
    objectSnap.reservedBit_ = 1;
    CHECK((objectSubBlockInterface->SetObjectSnap(objectSnap)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSnap(objectSnap);
    CHECK((objectSnap.objectSnapPresent_) == (1));
    CHECK((objectSnap.objectSnapTolExists_) == (1));
    CHECK((objectSnap.objectSnapTolerance_) == (0xFFF));
    CHECK((objectSnap.reservedBit_) == (0));

    // objectSnapPresent_ = 0, objectSnapTolExists_ and objectSnapTolerance_ not
    // zero (objectSnapTolExists_ = 1, objectSnapTolerance_ = maximum value)
    // Expect objectSnapTolExists_ and objectSnapTolerance_ to remain at 0
    //
    objectSnap.objectSnapPresent_ = 0;
    objectSnap.objectSnapTolExists_ = 1;
    objectSnap.objectSnapTolerance_ = 0xFFF;
    objectSnap.reservedBit_ = 1;
    CHECK((objectSubBlockInterface->SetObjectSnap(objectSnap)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSnap(objectSnap);
    CHECK((objectSnap.objectSnapPresent_) == (0));
    CHECK((objectSnap.objectSnapTolExists_) == (0));
    CHECK((objectSnap.objectSnapTolerance_) == (0));
    CHECK((objectSnap.reservedBit_) == (0));

    // Test object 9-zone gains
    IABObjectZoneGain9 objectZoneGains9, objectZoneGains9Get;
    float zoneGain;

    // Default
    objectSubBlockInterface->GetObjectZoneGains9(objectZoneGains9Get);
    CHECK((objectZoneGains9Get.objectZoneControl_) == (0));

    // Set prefix to unity gain
    objectZoneGains9.objectZoneControl_ = 1;
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      objectZoneGains9.zoneGains_[i].setIABZoneGain(1.0f);
    }

    CHECK((objectSubBlockInterface->SetObjectZoneGains9(objectZoneGains9)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectZoneGains9(objectZoneGains9Get);
    CHECK((objectZoneGains9Get.objectZoneControl_) == (1));
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      zoneGain = objectZoneGains9Get.zoneGains_[i].getIABZoneGain();
      CHECK((zoneGain) == (1.0f));
      CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainPrefix()) ==
            (kIABZoneGainPrefix_Unity));
      CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainInStreamValue()) ==
            (0x3FF));
    }

    // Set prefix to zero gain
    objectZoneGains9.objectZoneControl_ = 1;
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      objectZoneGains9.zoneGains_[i].setIABZoneGain(0.0f);
    }

    CHECK((objectSubBlockInterface->SetObjectZoneGains9(objectZoneGains9)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectZoneGains9(objectZoneGains9Get);
    CHECK((objectZoneGains9Get.objectZoneControl_) == (1));
    for (uint32_t i = 0; i < 9; i++) {
      zoneGain = objectZoneGains9Get.zoneGains_[i].getIABZoneGain();
      CHECK((zoneGain) == (0.0f));
      CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainPrefix()) ==
            (kIABZoneGainPrefix_Silence));
      CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainInStreamValue()) ==
            (0));
    }

    // Set prefix to gain in stream. Set gain to different values
    objectZoneGains9.objectZoneControl_ = 1;
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      objectZoneGains9.zoneGains_[i].setIABZoneGain(0.1f *
                                                    static_cast<float>(i));
    }

    CHECK((objectSubBlockInterface->SetObjectZoneGains9(objectZoneGains9)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectZoneGains9(objectZoneGains9Get);
    CHECK((objectZoneGains9Get.objectZoneControl_) == (1));
    for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
      zoneGain = objectZoneGains9Get.zoneGains_[i].getIABZoneGain();
      CHECK((std::fabs(zoneGain - 0.1f * static_cast<float>(i))) <
            (0.001f)); // Quatization to be less than 0.2%
      if (i == 0) {
        CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainPrefix()) ==
              (kIABZoneGainPrefix_Silence));
        CHECK(
            (objectZoneGains9Get.zoneGains_[i].getIABZoneGainInStreamValue()) ==
            (0));
      } else {
        CHECK((objectZoneGains9Get.zoneGains_[i].getIABZoneGainPrefix()) ==
              (kIABZoneGainPrefix_InStream));
        CHECK(
            (objectZoneGains9Get.zoneGains_[i].getIABZoneGainInStreamValue()) ==
            (static_cast<uint16_t>(floor(zoneGain * 1023.0f + 0.5f))));
      }
    }

    IABObjectZoneGain iabZoneGain;
    CHECK((iabZoneGain.setIABZoneGain(1.1f)) == (kIABBadArgumentsError));
    CHECK((iabZoneGain.setIABZoneGain(-0.1f)) == (kIABBadArgumentsError));

    // Test object spread
    IABObjectSpread objectSpread, objectSpreadGet;
    float spreadXYZ, spreadY, spreadZ;

    // below bottom limit (negative value)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_LowResolution_1D,
                                           -0.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    // exceed top limit (> 1.0f)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_LowResolution_1D,
                                           1.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    // below bottom limit (negative value)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D,
                                           -0.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    // exceed top limit (> 1.0f)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D,
                                           1.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    // below bottom limit (negative value)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           -0.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           0.0f, -0.1f, 0.0f)) ==
          (kIABBadArgumentsError));

    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           0.0f, 0.0f, -0.1f)) ==
          (kIABBadArgumentsError));

    // exceed top limit (> 1.0f)
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           1.1f, 0.0f, 0.0f)) ==
          (kIABBadArgumentsError));

    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           0.0f, 1.1f, 0.0f)) ==
          (kIABBadArgumentsError));
    CHECK((objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                           0.0f, 0.0f, 1.1f)) ==
          (kIABBadArgumentsError));

    // Low res, spread @ unsigned 8-bit maximum value (0xFF)
    objectSpread.setIABObjectSpread(kIABSpreadMode_LowResolution_1D, 1.0f, 1.0f,
                                    1.0f);
    CHECK((objectSubBlockInterface->SetObjectSpread(objectSpread)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSpread(objectSpreadGet);
    objectSpreadGet.getIABObjectSpread(spreadXYZ, spreadY, spreadZ);
    CHECK((spreadXYZ) == (1.0f));
    CHECK((spreadY) == (1.0f));
    CHECK((spreadZ) == (1.0f));
    CHECK((objectSpreadGet.getIABObjectSpreadMode()) ==
          (kIABSpreadMode_LowResolution_1D));
    CHECK((objectSpreadGet.getStreamSpreadXYZ()) == (255));
    CHECK((objectSpreadGet.getStreamSpreadY()) == (255));
    CHECK((objectSpreadGet.getStreamSpreadZ()) == (255));

    // Hi res 1D, spread @ unsigned 12-bit minimum value
    objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 0.0f,
                                    0.0f, 0.0f);
    CHECK((objectSubBlockInterface->SetObjectSpread(objectSpread)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSpread(objectSpreadGet);
    objectSpreadGet.getIABObjectSpread(spreadXYZ, spreadY, spreadZ);
    CHECK((spreadXYZ) == (0.0f));
    CHECK((spreadY) == (0.0f));
    CHECK((spreadZ) == (0.0f));
    CHECK((objectSpreadGet.getIABObjectSpreadMode()) ==
          (kIABSpreadMode_HighResolution_1D));
    CHECK((objectSpreadGet.getStreamSpreadXYZ()) == (0));
    CHECK((objectSpreadGet.getStreamSpreadY()) == (0));
    CHECK((objectSpreadGet.getStreamSpreadZ()) == (0));

    // Hi res 1D, spread @ unsigned 12-bit maximum value
    objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_1D, 1.0f,
                                    1.0f, 1.0f);
    CHECK((objectSubBlockInterface->SetObjectSpread(objectSpread)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSpread(objectSpreadGet);
    objectSpreadGet.getIABObjectSpread(spreadXYZ, spreadY, spreadZ);
    CHECK((spreadXYZ) == (1.0f));
    CHECK((spreadY) == (1.0f));
    CHECK((spreadZ) == (1.0f));
    CHECK((objectSpreadGet.getIABObjectSpreadMode()) ==
          (kIABSpreadMode_HighResolution_1D));
    CHECK((objectSpreadGet.getStreamSpreadXYZ()) == (4095));
    CHECK((objectSpreadGet.getStreamSpreadY()) == (4095));
    CHECK((objectSpreadGet.getStreamSpreadZ()) == (4095));

    // Hi res 1D, spread @ unsigned different values
    objectSpread.setIABObjectSpread(kIABSpreadMode_HighResolution_3D, 0.0f,
                                    0.5f, 1.0f);
    CHECK((objectSubBlockInterface->SetObjectSpread(objectSpread)) ==
          (kIABNoError));
    objectSubBlockInterface->GetObjectSpread(objectSpreadGet);
    objectSpreadGet.getIABObjectSpread(spreadXYZ, spreadY, spreadZ);
    CHECK((spreadXYZ) == (0.0f));
    CHECK((spreadY) == (0.5f));
    CHECK((spreadZ) == (1.0f));
    CHECK((objectSpreadGet.getIABObjectSpreadMode()) ==
          (kIABSpreadMode_HighResolution_3D));
    CHECK((objectSpreadGet.getStreamSpreadXYZ()) == (0));
    CHECK((objectSpreadGet.getStreamSpreadY()) == (2048));
    CHECK((objectSpreadGet.getStreamSpreadZ()) == (4095));

    // Test object decor coef
    IABDecorCoeff decorCoef, decorCoefGet;

    // Default
    objectSubBlockInterface->GetDecorCoef(decorCoefGet);
    CHECK((decorCoefGet.decorCoefPrefix_) == (kIABDecorCoeffPrefix_NoDecor));
    CHECK((decorCoefGet.decorCoef_) == (0));

    // Set to maximum decor
    decorCoef.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    decorCoef.decorCoef_ = 0; // value not relevant/used in this prefix
    CHECK((objectSubBlockInterface->SetDecorCoef(decorCoef)) == (kIABNoError));
    objectSubBlockInterface->GetDecorCoef(decorCoefGet);
    CHECK((decorCoefGet.decorCoefPrefix_) == (kIABDecorCoeffPrefix_MaxDecor));
    CHECK((decorCoefGet.decorCoef_) == (0));

    // Set to coeff in stream. Coefficient is 8-bit unsigned. Set to maximum
    // value.
    decorCoef.decorCoefPrefix_ = kIABDecorCoeffPrefix_DecorCoeffInStream;
    decorCoef.decorCoef_ = 0xFF;
    CHECK((objectSubBlockInterface->SetDecorCoef(decorCoef)) == (kIABNoError));
    objectSubBlockInterface->GetDecorCoef(decorCoefGet);
    CHECK((decorCoefGet.decorCoefPrefix_) ==
          (kIABDecorCoeffPrefix_DecorCoeffInStream));
    CHECK((decorCoefGet.decorCoef_) == (0xFF));

    IABObjectSubBlockInterface::Delete(objectSubBlockInterface);
  }

  // **********************************************

  // Functions to set up for Serialize tests

  // **********************************************

  void SetupPackerObjectSubBlock() {
    REQUIRE((iabPackerObjectSubBlock_->SetPanInfoExists(panInfoExists_)) ==
            (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetObjectGain(objectGain_)) ==
            (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetObjectPositionFromUnitCube(
                objectPosition_)) == (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetObjectSnap(objectSnap_)) ==
            (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetObjectZoneGains9(zoneGain_)) ==
            (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetObjectSpread(objectSpread_)) ==
            (kIABNoError));
    REQUIRE((iabPackerObjectSubBlock_->SetDecorCoef(objectDecorCoef_)) ==
            (kIABNoError));
  }

  void SetZoneGain(uint8_t iObjectZoneControl_,
                   IABZoneGainPrefixType iGainPrefix) {
    zoneGain_.objectZoneControl_ = iObjectZoneControl_;

    if (1 == iObjectZoneControl_) {
      // Set prefix to gain in stream. Set gain to different values
      for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
        if (kIABZoneGainPrefix_Silence == iGainPrefix) {
          REQUIRE((zoneGain_.zoneGains_[i].setIABZoneGain(
                      static_cast<float>(0.0f))) == (kIABNoError));
        } else if (kIABZoneGainPrefix_Unity == iGainPrefix) {
          REQUIRE((zoneGain_.zoneGains_[i].setIABZoneGain(
                      static_cast<float>(1.0f))) == (kIABNoError));
        } else {
          REQUIRE((zoneGain_.zoneGains_[i].setIABZoneGain(
                      0.1f * static_cast<float>(i))) == (kIABNoError));
        }
      }
    }
  }

  // **********************************************

  // Functions for DeSerialize tests

  // **********************************************

  void VerifyDeSerializedObjectSubBlock() {
    uint1_t panInfoExists;
    IABGain objectGain;
    CartesianPosInUnitCube objectPosition;
    IABObjectSnap objectSnap;
    IABObjectZoneGain9 zoneGain;
    IABObjectSpread objectSpread;
    IABDecorCoeff objectDecorCoef;

    iabParserObjectSubBlock_->GetPanInfoExists(panInfoExists);

    REQUIRE((panInfoExists) == (panInfoExists_));

    if (panInfoExists_) {
      iabParserObjectSubBlock_->GetObjectGain(objectGain);
      iabParserObjectSubBlock_->GetObjectPositionToUnitCube(objectPosition);
      iabParserObjectSubBlock_->GetObjectSnap(objectSnap);
      iabParserObjectSubBlock_->GetObjectZoneGains9(zoneGain);
      iabParserObjectSubBlock_->GetObjectSpread(objectSpread);
      iabParserObjectSubBlock_->GetDecorCoef(objectDecorCoef);

      CHECK(((objectGain == objectGain_)) == (true));
      CHECK(((objectPosition == objectPosition_)) == (true));
      CHECK(((objectSpread == objectSpread_)) == (true));

      CHECK((objectSnap.objectSnapPresent_) ==
            (objectSnap_.objectSnapPresent_));

      if (1 == objectSnap.objectSnapPresent_) {
        CHECK((objectSnap.objectSnapTolExists_) ==
              (objectSnap_.objectSnapTolExists_));

        if (1 == objectSnap.objectSnapTolExists_) {
          CHECK((objectSnap.objectSnapTolerance_) ==
                (objectSnap_.objectSnapTolerance_));
        }
      }

      REQUIRE((zoneGain.objectZoneControl_) == (zoneGain_.objectZoneControl_));

      if (1 == zoneGain.objectZoneControl_) {
        for (uint32_t i = 0; i < kIABObjectZoneCount9; i++) {
          CHECK(((zoneGain.zoneGains_[i] == zoneGain_.zoneGains_[i])) ==
                (true));
        }
      }
    }
  }

  // **********************************************

  // Function to test Serialize() and DeSerialize()

  // **********************************************

  void TestSerializeDeSerialize() {

    // Test case: panInfoExists_ = 0
    panInfoExists_ = 0;
    RunSerializeDeSerializeTestCase();

    // Set panInfoExists_ = 1 for remaining tests

    panInfoExists_ = 1;

    objectPosition_.setIABObjectPosition(0.0f, 0.0f, 0.0f);

    // objectSnapPresent_ = 0
    objectSnap_.objectSnapPresent_ = 0;
    objectSnap_.objectSnapTolExists_ = 0;
    objectSnap_.objectSnapTolerance_ = 0;

    zoneGain_.objectZoneControl_ = 0;

    REQUIRE((objectSpread_.setIABObjectSpread(kIABSpreadMode_LowResolution_1D,
                                              0.0f, 0.0f, 0.0f)) ==
            (kIABNoError));
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_NoDecor;
    objectDecorCoef_.decorCoef_ = 0; // A random test value

    // Test case: object gain = silence
    REQUIRE((objectGain_.setIABGain(0.0f)) == (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: object gain = 0.1
    REQUIRE((objectGain_.setIABGain(0.1f)) == (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: object gain = 0.5
    REQUIRE((objectGain_.setIABGain(0.5f)) == (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: object gain = unity
    REQUIRE((objectGain_.setIABGain(1.0f)) == (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test object position [0,0,0]
    REQUIRE((objectPosition_.setIABObjectPosition(0.0f, 0.0f, 0.0f)) ==
            (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test object position [0,0,0]
    REQUIRE((objectPosition_.setIABObjectPosition(0.1f, 0.5f, 1.0f)) ==
            (kIABNoError)); // non zero position, different values
    RunSerializeDeSerializeTestCase();

    // Test object position [1,1,1]
    REQUIRE((objectPosition_.setIABObjectPosition(1.0f, 1.0f, 1.0f)) ==
            (kIABNoError)); // At max position
    RunSerializeDeSerializeTestCase();

    // Test case: snap present, snap tolerance does not exist
    objectSnap_.objectSnapPresent_ = 1;
    objectSnap_.objectSnapTolExists_ = 0;
    objectSnap_.objectSnapTolerance_ = 0;
    RunSerializeDeSerializeTestCase();

    // Test case: snap present, snap tolerance exists, tolerance = at minimum
    objectSnap_.objectSnapPresent_ = 1;
    objectSnap_.objectSnapTolExists_ = 1;
    objectSnap_.objectSnapTolerance_ = 0;
    RunSerializeDeSerializeTestCase();

    // Test case: snap present, snap tolerance exists, tolerance = at maximum
    // (unsigned 12-bit = 0xFFF)
    objectSnap_.objectSnapPresent_ = 1;
    objectSnap_.objectSnapTolExists_ = 1;
    objectSnap_.objectSnapTolerance_ = 0xFFF;
    RunSerializeDeSerializeTestCase();

    // Test case: Low res 1-D mode, non-zero spread, note that in 1-D mode, 2nd
    // and 3rd parameters are ignored
    objectSnap_.objectSnapPresent_ = 0; // set snap present to 0
    REQUIRE((objectSpread_.setIABObjectSpread(kIABSpreadMode_LowResolution_1D,
                                              0.5f, 0.2f, 0.3f)) ==
            (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: High res 1-D mode, non-zero spread, note that in 1-D mode, 2nd
    // and 3rd parameters are ignored
    REQUIRE((objectSpread_.setIABObjectSpread(kIABSpreadMode_HighResolution_1D,
                                              0.5f, 0.2f, 0.3f)) ==
            (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: High res 3-D mode, non-zero spread
    REQUIRE((objectSpread_.setIABObjectSpread(kIABSpreadMode_HighResolution_3D,
                                              0.5f, 0.2f, 0.3f)) ==
            (kIABNoError));
    RunSerializeDeSerializeTestCase();

    // Test case: decor prefix = maximum decor
    REQUIRE((objectSpread_.setIABObjectSpread(kIABSpreadMode_LowResolution_1D,
                                              0.0f, 0.0f, 0.0f)) ==
            (kIABNoError)); // change spread mode to low res 1-D
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    RunSerializeDeSerializeTestCase();

    // Test case: decor prefix = decor coefficient in stream, coefficient = 0
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    objectDecorCoef_.decorCoef_ = 0;
    RunSerializeDeSerializeTestCase();

    // Test case: decor prefix = decor coefficient in stream, coefficient =
    // 0x40, a random non-zero test value
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    objectDecorCoef_.decorCoef_ = 0x40;
    RunSerializeDeSerializeTestCase();

    // Test case: decor prefix = decor coefficient in stream, coefficient =
    // coefficient = 0xFF (maximum value for 8-bit range)
    objectDecorCoef_.decorCoefPrefix_ = kIABDecorCoeffPrefix_MaxDecor;
    objectDecorCoef_.decorCoef_ = 0xFF;
    RunSerializeDeSerializeTestCase();

    // Test case: zoneGain control = 1, prefix = unity
    objectDecorCoef_.decorCoefPrefix_ =
        kIABDecorCoeffPrefix_NoDecor; // change to no decor
    SetZoneGain(1, kIABZoneGainPrefix_Unity);
    RunSerializeDeSerializeTestCase();

    // Test case: zoneGain control = 1, prefix = silence
    SetZoneGain(1, kIABZoneGainPrefix_Silence);
    RunSerializeDeSerializeTestCase();

    // Test case: zoneGain control = 1, prefix = gain in stream, using fixed
    // non-zero gains
    SetZoneGain(1, kIABZoneGainPrefix_InStream);
    RunSerializeDeSerializeTestCase();
  }

  void RunSerializeDeSerializeTestCase() {
    // Create IAB object subBlock (packer) to Serialize stream buffer
    iabPackerObjectSubBlock_ = new IABObjectSubBlock();
    REQUIRE((NULL != iabPackerObjectSubBlock_));

    // Create IAB object subBlock (parser) to de-serialize stream buffer
    iabParserObjectSubBlock_ = new IABObjectSubBlock();
    REQUIRE((NULL != iabParserObjectSubBlock_));

    // Set up IAB packer object subBlock
    SetupPackerObjectSubBlock();

    // stream to hold serialized bitstream
    std::stringstream objectSubBlockStream(std::stringstream::in |
                                           std::stringstream::out |
                                           std::stringstream::binary);

    // stream writer for serialing
    StreamWriter objectSubBlockWriter(objectSubBlockStream);

    // Serialize object subBlock into stream
    REQUIRE((iabPackerObjectSubBlock_->Serialize(objectSubBlockWriter)) ==
            (kIABNoError));

    // If panInfoExists_ = 0, there is only 1 bit to write and current
    // streamwritter will only write a minimum of 8 bits to buffer. Use align()
    // to force a write so panInfoExists_ = 0 can be tested. Align() would not
    // affect the panInfoExists_ = 1 test case
    objectSubBlockWriter.align();

    // stream reader for de-serializing object subBlock from stream
    StreamReader objectSubBlockReader(objectSubBlockStream);

    // DeSerialize object subBlock from stream
    REQUIRE((iabParserObjectSubBlock_->DeSerialize(objectSubBlockReader)) ==
            (kIABNoError));

    // Verify deserialized bed channel
    VerifyDeSerializedObjectSubBlock();

    delete iabPackerObjectSubBlock_;
    delete iabParserObjectSubBlock_;
  }

private:
  IABObjectSubBlock *iabPackerObjectSubBlock_;
  IABObjectSubBlock *iabParserObjectSubBlock_;

  uint1_t panInfoExists_;
  IABGain objectGain_;
  CartesianPosInUnitCube objectPosition_;
  IABObjectSnap objectSnap_;
  IABObjectZoneGain9 zoneGain_;
  IABObjectSpread objectSpread_;
  IABDecorCoeff objectDecorCoef_;
};

// ********************
// Run tests
// ********************

// Run IABChannel element setters and getters API tests
TEST_CASE_METHOD(IABObjectSubBlock_Test,
                 "IABObjectSubBlock_Test.Test_Setters_Getters_APIs") {
  TestSetterGetterAPIs();
}

// Run serial, then deSerialize tests
TEST_CASE_METHOD(IABObjectSubBlock_Test,
                 "IABObjectSubBlock_Test.Test_Serialize_DeSerialize") {
  TestSerializeDeSerialize();
}

} // namespace
