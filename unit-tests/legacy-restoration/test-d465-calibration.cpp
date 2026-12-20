// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
//#cmake: static!
#include <unit-tests/test.h>
#include <src/ds/d400/d400-private.h>
#include <src/ds/ds-calib-parsers.h>

TEST_CASE("D465 discovery and BMI085 fallback preserve D455 calibration", "[legacy-restoration]")
{
    using namespace librealsense;
    CHECK(ds::RS465_PID == 0x0b4d);
    CHECK(ds::rs400_sku_pid.count(ds::RS465_PID) == 1);
    CHECK(ds::d400_multi_sensors_pid.count(ds::RS465_PID) == 1);
    CHECK(ds::d400_hid_sensors_pid.count(ds::RS465_PID) == 1);
    CHECK(ds::d400_hid_bmi_085_pid.count(ds::RS465_PID) == 1);
    CHECK(ds::d400_hid_bmi_055_pid.count(ds::RS465_PID) == 0);
    dm_v2_imu_calib_parser d465({}, ds::RS465_PID, false);
    auto extrinsics = d465.get_extrinsic_to(RS2_STREAM_GYRO);
    CHECK(extrinsics.translation[0] == -0.10125f);
    CHECK(extrinsics.translation[1] == -0.00375f);
    CHECK(extrinsics.translation[2] == -0.0013f);
    auto rotation = d465.imu_to_depth_alignment();
    CHECK(rotation(0,0) == 1.f);
    CHECK(rotation(1,1) == 1.f);
    CHECK(rotation(2,2) == 1.f);
    dm_v2_imu_calib_parser d455({}, ds::RS455_PID, false);
    extrinsics = d455.get_extrinsic_to(RS2_STREAM_GYRO);
    CHECK(extrinsics.translation[0] == -0.03022f);
    CHECK(extrinsics.translation[1] == 0.0074f);
    CHECK(extrinsics.translation[2] == 0.01602f);
    rotation = d455.imu_to_depth_alignment();
    CHECK(rotation(0,0) == -1.f);
    CHECK(rotation(1,1) == 1.f);
    CHECK(rotation(2,2) == -1.f);
}
