// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <cstdint>
namespace rsimpl {
constexpr bool is_sdk1_legacy_camera(uint16_t vendor, uint16_t product)
{
    return vendor == 0x8086 && (product == 0x0a66 || product == 0x0a80
        || product == 0x0abf || product == 0x0acb);
}
}
