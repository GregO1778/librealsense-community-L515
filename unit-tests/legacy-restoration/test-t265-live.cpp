// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
//#test:device T265*
#include <unit-tests/test.h>
#include <librealsense2/rs.hpp>

TEST_CASE("Restored T265 extension and pose and wheel interfaces", "[legacy-restoration][live]")
{
    rs2::context ctx("{\"inherit\":false,\"dds\":false,\"device-mask\":16}");
    auto devices = ctx.query_devices(RS2_PRODUCT_LINE_T200);
    if (!devices.size()) { SKIP("No T265 connected"); }
    auto dev = devices[0];
    REQUIRE(dev.is<rs2::tm2>()); // Assertion removed from Positional_Sensors_API.
    REQUIRE(dev.first<rs2::pose_sensor>());
    REQUIRE(dev.is<rs2::tm2>()); // Assertion removed from Wheel_Odometry_API.
    REQUIRE(dev.first<rs2::wheel_odometer>());
    rs2::config config;
    config.enable_device(dev.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER));
    config.enable_stream(RS2_STREAM_POSE, RS2_FORMAT_6DOF);
    rs2::pipeline pipeline(ctx);
    pipeline.start(config);
    for (int i = 0; i < 10; ++i)
    {
        auto frames = pipeline.wait_for_frames(15000);
        auto pose = frames.first_or_default(RS2_STREAM_POSE).as<rs2::pose_frame>();
        REQUIRE(pose);
        auto data = pose.get_pose_data();
        CHECK(data.tracker_confidence <= 3);
        CHECK(data.mapper_confidence <= 3);
    }
    pipeline.stop();
}
