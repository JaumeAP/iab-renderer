// Copyright © 2026 Jaume Puig. All rights reserved. See LICENSE.

// The index of the extended source cache of VBAPRenderer: the key of an
// extended source and its hash.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "renderer/VBAPRenderer/VBAPRenderer.h"
#include "renderer/VBAPRenderer/VBAPRendererDataStructures.h"

namespace IABVBAP {

std::size_t VBAPRenderer::CacheKeyHash::operator()(CacheKey const &iKey) const {
  uint64_t hash =
      1469598103934665603ULL; // FNV-1a over the bits of the six floats
  for (std::size_t i = 0; i < iKey.size(); i++) {
    uint32_t bits;
    std::memcpy(&bits, &iKey[i], sizeof bits);
    hash = (hash ^ bits) * 1099511628211ULL;
  }
  return static_cast<std::size_t>(hash);
}

bool VBAPRenderer::MakeCacheKey(vbapRendererExtendedSource const &iSource,
                                CacheKey &oKey) {
  oKey[0] = iSource.position_.x;
  oKey[1] = iSource.position_.y;
  oKey[2] = iSource.position_.z;
  oKey[3] = iSource.aperture_;
  oKey[4] = iSource.divergence_;
  oKey[5] = iSource.extSourceGain_;
  for (std::size_t i = 0; i < oKey.size(); i++) {
    if (std::isnan(oKey[i])) {
      return false;
    }
    oKey[i] += 0.0f; // -0 becomes +0, which operator== finds equal
  }
  return true;
}

void VBAPRenderer::RebuildPreviouslyRenderedIndex() {
  previouslyRenderedIndex_.clear();
  for (std::size_t i = 0; i < previouslyRenderedExtendedSources_.size(); i++) {
    CacheKey key;
    if (MakeCacheKey(previouslyRenderedExtendedSources_[i], key)) {
      previouslyRenderedIndex_.emplace(
          key,
          i); // keeps the first entry of a key, as the linear search found it
    }
  }
}

} // namespace IABVBAP
