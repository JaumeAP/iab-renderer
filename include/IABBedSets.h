// Copyright (c) 2026 Jaume Puig. All rights reserved.
// Proprietary: see LICENSE.

// The IAB channel sets of the cinema subprofile and of the bitstream: 7.1DS and 9.1OH (RDD 57 6.2, ST 428-12 Annex C,
// ST 2098-5 Annex C), and the 34 channel IDs of ST 2098-2:2019 that IMF takes as they are. Header only, standard library
// and IABDataTypes.h. Static only.

#ifndef IABLIB_BED_SETS_H
#define IABLIB_BED_SETS_H

#include <IABDataTypes.h>

#include <algorithm>
#include <array>

namespace SMPTE {
namespace ImmersiveAudioBitstream {

// The two bed soundfields of an IAB cinema composition (RDD 57 6.2); its bed is one of them or a subset of one, so of
// NineOneOh, which holds SevenOneDs. Static only.
class IabCinemaBeds {
public:
    IabCinemaBeds() = delete;

    // 7.1DS: L, C, R, Lss, Rss, Lrs, Rrs, LFE (ST 428-12 Annex C).
    static std::array<IABChannelIDType, 8> const &SevenOneDs() {
        static std::array<IABChannelIDType, 8> const kSet{{
            kIABChannelID_Left,
            kIABChannelID_Center,
            kIABChannelID_Right,
            kIABChannelID_LeftSideSurround,
            kIABChannelID_RightSideSurround,
            kIABChannelID_LeftRearSurround,
            kIABChannelID_RightRearSurround,
            kIABChannelID_LFE,
        }};
        return kSet;
    }

    // 9.1OH: 7.1DS with Lts and Rts (ST 2098-5 Annex C); the channels of RDD 57 table 1 item B2.
    static std::array<IABChannelIDType, 10> const &NineOneOh() {
        static std::array<IABChannelIDType, 10> const kSet{{
            kIABChannelID_Left,
            kIABChannelID_Center,
            kIABChannelID_Right,
            kIABChannelID_LeftSideSurround,
            kIABChannelID_RightSideSurround,
            kIABChannelID_LeftRearSurround,
            kIABChannelID_RightRearSurround,
            kIABChannelID_LFE,
            kIABChannelID_LeftTopSurround,
            kIABChannelID_RightTopSurround,
        }};
        return kSet;
    }
};

// The channel set of ST 2098-2:2019 (34 channel IDs), as IMF takes it. Static only.
class ImfBeds {
public:
    ImfBeds() = delete;

    // The 34 channel IDs.
    static std::array<IABChannelIDType, 34> const &ChannelSet() {
        static std::array<IABChannelIDType, 34> const kSet{{
            kIABChannelID_Left,
            kIABChannelID_LeftCenter,
            kIABChannelID_Center,
            kIABChannelID_RightCenter,
            kIABChannelID_Right,
            kIABChannelID_LeftSideSurround,
            kIABChannelID_LeftSurround,
            kIABChannelID_LeftRearSurround,
            kIABChannelID_RightRearSurround,
            kIABChannelID_RightSideSurround,
            kIABChannelID_RightSurround,
            kIABChannelID_LeftTopSurround,
            kIABChannelID_RightTopSurround,
            kIABChannelID_LFE,
            kIABChannelID_LeftHeight,
            kIABChannelID_RightHeight,
            kIABChannelID_CenterHeight,
            kIABChannelID_LeftSurroundHeight,
            kIABChannelID_RightSurroundHeight,
            kIABChannelID_LeftSideSurroundHeight,
            kIABChannelID_RightSideSurroundHeight,
            kIABChannelID_LeftRearSurroundHeight,
            kIABChannelID_RightRearSurroundHeight,
            kIABChannelID_TopSurround,
            kIABChannelID_LeftTopFront,
            kIABChannelID_RightTopFront,
            kIABChannelID_LeftTopBack,
            kIABChannelID_RightTopBack,
            kIABChannelID_TopSideLeft,
            kIABChannelID_TopSideRight,
            kIABChannelID_LFE1,
            kIABChannelID_LFE2,
            kIABChannelID_FrontLeft,
            kIABChannelID_FrontRight,
        }};
        return kSet;
    }

    static bool InChannelSet(IABChannelIDType iId) {
        auto const &set = ChannelSet();
        return std::find(set.begin(), set.end(), iId) != set.end();
    }
};

} // namespace ImmersiveAudioBitstream
} // namespace SMPTE

#endif // #ifndef IABLIB_BED_SETS_H
