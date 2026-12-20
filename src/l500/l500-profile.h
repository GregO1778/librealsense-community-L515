// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <src/core/stream-profile.h>
namespace librealsense {
// Confidence pixels contain two packed nibbles before rotation/unpacking.
inline void l500_confidence_resolution(uint32_t & width, uint32_t & height)
{
    std::swap(width, height);
    height *= 2;
}
}
