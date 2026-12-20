// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace librealsense { namespace sr300_checked {
inline bool timestamp(const void * data, size_t size, uint32_t & result)
{
    if (!data || size < sizeof(result))
        return false;
    std::memcpy(&result, data, sizeof(result));
    return true;
}
inline uint32_t elapsed(uint32_t previous, uint32_t current)
{
    return current - previous;
}
} }
