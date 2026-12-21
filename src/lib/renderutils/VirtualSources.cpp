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

#include "renderutils/VirtualSources.h"
#include <algorithm>
#include <assert.h>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <vector>

namespace RenderUtils {

VirtualSourceTree::VirtualSourceTree(
    std::vector<VirtualSource>::size_type pSpeakerGainCount)
    : fSpeakerGainCount(pSpeakerGainCount) {}

void VirtualSourceTree::build(
    const std::vector<VirtualSource>::const_iterator &fStart,
    const std::vector<VirtualSource>::const_iterator &fEnd) {
  std::size_t const count = fSpeakerGainCount;
  std::size_t const n = static_cast<std::size_t>(std::distance(fStart, fEnd));

  fLeafThetaIndices.clear();
  fLeafThetaIndices.reserve(n);
  fPrefixGains.assign((n + 1) * count, 0.0);

  std::size_t k = 0;

  for (std::vector<VirtualSource>::const_iterator i = fStart; i != fEnd;
       i++, k++) {
    assert((*i).fSpeakerGains.size() == count);
    assert(fLeafThetaIndices.empty() ||
           (*i).fThetaIndex > fLeafThetaIndices.back());

    fLeafThetaIndices.push_back((*i).fThetaIndex);

    for (std::size_t g = 0; g < count; g++) {
      fPrefixGains[(k + 1) * count + g] =
          fPrefixGains[k * count + g] +
          static_cast<double>((*i).fSpeakerGains[g]);
    }
  }
}

int VirtualSourceTree::averageGainsOverRange(
    int pQueryLow, int pQueryHigh, std::vector<float> &pSpeakerGains) const {
  assert(pSpeakerGains.size() == fSpeakerGainCount);

  std::size_t const count = fSpeakerGainCount;

  std::size_t const first = static_cast<std::size_t>(
      std::lower_bound(fLeafThetaIndices.begin(), fLeafThetaIndices.end(),
                       pQueryLow) -
      fLeafThetaIndices.begin());
  std::size_t const last = static_cast<std::size_t>(
      std::upper_bound(fLeafThetaIndices.begin(), fLeafThetaIndices.end(),
                       pQueryHigh) -
      fLeafThetaIndices.begin());

  if (last <= first) {
    return 0;
  }

  // data() rather than operator[]: with no gains per source the table is empty.
  double const *high = fPrefixGains.data() + last * count;
  double const *low = fPrefixGains.data() + first * count;

  for (std::size_t g = 0; g < count; g++) {
    pSpeakerGains[g] += static_cast<float>(high[g] - low[g]);
  }

  return static_cast<int>(last - first);
}

std::ostream &operator<<(std::ostream &pStream,
                         const HemisphereVirtualSources &pSources) {
  for (std::vector<LongitudeVirtualSources>::const_iterator i =
           pSources.fLongitudes.begin();
       i != pSources.fLongitudes.end(); i++) {
    pStream << "Phi: " << (*i).fPhi << "| Index:" << (*i).fPhiIndex
            << "| Theta Max:" << (*i).fMaxThetaIndex << '\n';
  }

  return pStream;
}

std::vector<LongitudeVirtualSources>::const_iterator
HemisphereVirtualSources::end() const {
  return fLongitudes.end();
}

} // namespace RenderUtils
