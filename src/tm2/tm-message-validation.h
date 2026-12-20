// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace librealsense { namespace tm2_checked {
template<bool force_narrowing = false, typename T, typename S, size_t N, size_t M>
inline size_t copy_array(T (&destination)[N], S const (&source)[M])
{
    static_assert(N && N == M, "Tracking arrays must have equal nonzero lengths");
    static_assert(std::is_arithmetic<T>::value && std::is_arithmetic<S>::value, "Tracking arrays require arithmetic types");
    static_assert(force_narrowing || std::numeric_limits<T>::max() >= std::numeric_limits<S>::max(), "Narrowing requires explicit opt-in");
    for (size_t i = 0; i < N; ++i)
        destination[i] = static_cast<T>(source[i]);
    return N;
}
template<bool force_narrowing = false, typename T, typename S, size_t R, size_t C, size_t A, size_t B>
inline size_t copy_2darray(T (&destination)[R][C], S const (&source)[A][B])
{
    static_assert(R && C && R == A && C == B, "Tracking matrices must have equal nonzero dimensions");
    for (size_t i = 0; i < R; ++i)
        copy_array<force_narrowing>(destination[i], source[i]);
    return R * C;
}
inline bool message(const void * data, size_t actual, size_t capacity, size_t minimum)
{
    if (!data || actual < sizeof(uint32_t) || actual < minimum || actual > capacity)
        return false;
    uint32_t declared;
    std::memcpy(&declared, data, sizeof(declared));
    return declared == actual;
}
inline bool array(size_t bytes, size_t offset, size_t count, size_t element)
{
    return element && offset <= bytes && count <= (bytes - offset) / element;
}
inline bool image(size_t bytes, size_t offset, size_t payload, int width, int height, int stride)
{
    if (width <= 0 || height <= 0 || stride < width || offset > bytes)
        return false;
    size_t rows = static_cast<size_t>(height), pitch = static_cast<size_t>(stride);
    return rows <= static_cast<size_t>(std::numeric_limits<int>::max()) / pitch
        && rows * pitch == payload && payload <= bytes - offset;
}
} }
