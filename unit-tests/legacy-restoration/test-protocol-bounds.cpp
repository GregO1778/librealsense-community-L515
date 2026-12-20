// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
#include <unit-tests/test.h>
#include <src/ivcam/sr300-timestamp.h>
#include <src/tm2/tm-message-validation.h>
#include <array>
#include <limits>

TEST_CASE("Restored camera protocols reject truncated and oversized data", "[legacy-restoration]")
{
    using namespace librealsense;
    std::array<uint8_t, 16> bytes{};
    uint32_t length = static_cast<uint32_t>(bytes.size());
    std::memcpy(bytes.data(), &length, sizeof(length));
    REQUIRE(tm2_checked::message(bytes.data(), 16, 16, 8));
    CHECK_FALSE(tm2_checked::message(nullptr, 16, 16, 8));
    CHECK_FALSE(tm2_checked::message(bytes.data(), 3, 16, 8));
    CHECK_FALSE(tm2_checked::message(bytes.data(), 8, 16, 8));
    CHECK_FALSE(tm2_checked::message(bytes.data(), 16, 15, 8));
    CHECK_FALSE(tm2_checked::message(bytes.data(), 16, 16, 17));
    CHECK(tm2_checked::array(16, 8, 2, 4));
    CHECK_FALSE(tm2_checked::array(16, 17, 1, 4));
    CHECK_FALSE(tm2_checked::array(16, 8, std::numeric_limits<size_t>::max(), 4));
    CHECK_FALSE(tm2_checked::array(16, 8, 1, 0));
    CHECK(tm2_checked::image(32, 16, 16, 4, 4, 4));
    CHECK_FALSE(tm2_checked::image(31, 16, 16, 4, 4, 4));
    CHECK_FALSE(tm2_checked::image(32, 16, 8, 4, 4, 4));
    CHECK_FALSE(tm2_checked::image(32, 16, 16, 4, 4, 3));
    CHECK_FALSE(tm2_checked::image(32, 16, 16, -1, 4, 4));
    CHECK_FALSE(tm2_checked::image(std::numeric_limits<size_t>::max(), 16, 16, 4, std::numeric_limits<int>::max(), 4));
    uint32_t timestamp = 99;
    CHECK_FALSE(sr300_checked::timestamp(bytes.data(), 3, timestamp));
    CHECK(timestamp == 99);
    CHECK_FALSE(sr300_checked::timestamp(nullptr, 4, timestamp));
    REQUIRE(sr300_checked::timestamp(bytes.data(), 4, timestamp));
    CHECK(timestamp == 16);
    CHECK(sr300_checked::elapsed(0xfffffff0u, 0x10u) == 32);
}
