// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
//#test:device SR3*
#include <unit-tests/test.h>
#include <librealsense2/rs.hpp>

TEST_CASE("Restored SR3xx profiles retain intrinsics and historical pipeline configurations", "[legacy-restoration][live]")
{
    rs2::context ctx("{\"inherit\":false,\"dds\":false,\"device-mask\":4}");
    auto devices = ctx.query_devices(RS2_PRODUCT_LINE_SR300);
    if (!devices.size()) { SKIP("No SR3xx connected"); }
    auto dev = devices[0];
    for (auto sensor : dev.query_sensors())
        for (auto profile : sensor.get_stream_profiles())
            if (auto video = profile.as<rs2::video_stream_profile>())
            {
                auto intrinsics = video.get_intrinsics();
                CHECK(intrinsics.width == video.width());
                CHECK(intrinsics.height == video.height());
            }
    auto serial = dev.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER);
    for (int depth_height : {480, 240})
    {
        rs2::config config;
        config.enable_device(serial);
        config.enable_stream(RS2_STREAM_DEPTH, 640, depth_height, RS2_FORMAT_Z16, 30);
        config.enable_stream(RS2_STREAM_COLOR, depth_height == 480 ? 1920 : 640,
                             depth_height == 480 ? 1080 : 480, RS2_FORMAT_RGB8, 30);
        if (depth_height == 240)
            config.enable_stream(RS2_STREAM_INFRARED, 1, 640, 240, RS2_FORMAT_Y8, 30);
        rs2::pipeline pipeline(ctx);
        pipeline.start(config);
        for (int i = 0; i < 5; ++i)
        {
            auto frames = pipeline.wait_for_frames(15000);
            REQUIRE(frames.get_depth_frame());
            REQUIRE(frames.get_color_frame());
            if (depth_height == 240) REQUIRE(frames.get_infrared_frame(1));
        }
        pipeline.stop();
    }
}
