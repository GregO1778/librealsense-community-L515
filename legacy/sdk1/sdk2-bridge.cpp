// License: Apache 2.0. See LICENSE file in root directory.
// Explicit SDK1-to-SDK2 depth bridge; no changes to SDK2 hardware drivers.
#include <librealsense/rs.hpp>
#include <librealsense2/hpp/rs_internal.hpp>
#include <librealsense2/rs.hpp>
#include <iostream>
#include <cstring>
#include <limits>

int main(int argc, char ** argv)
try
{
    if (argc > 1 && std::string(argv[1]) == "--help")
    {
        std::cout << "rs-sdk1-bridge [--depth-smoke]\n"
                     "Enumerate SDK1 cameras, or forward 60 depth frames through SDK2.\n";
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) != "--depth-smoke")
        throw std::invalid_argument("Unknown argument");
    rs::context legacy;
    for (int i = 0; i < legacy.get_device_count(); ++i)
        std::cout << legacy.get_device(i)->get_name() << " "
                  << legacy.get_device(i)->get_serial() << '\n';
    if (argc == 1) return 0;
    if (!legacy.get_device_count())
    {
        std::cerr << "No SDK1 camera connected; streaming test skipped.\n";
        return 4;
    }
    auto camera = legacy.get_device(0);
    camera->enable_stream(rs::stream::depth, rs::preset::best_quality);
    auto calibration = camera->get_stream_intrinsics(rs::stream::depth);
    rs2_intrinsics intrinsics{};
    intrinsics.width = calibration.width; intrinsics.height = calibration.height;
    intrinsics.ppx = calibration.ppx; intrinsics.ppy = calibration.ppy;
    intrinsics.fx = calibration.fx; intrinsics.fy = calibration.fy;
    switch (calibration.model())
    {
    case rs::distortion::none: intrinsics.model = RS2_DISTORTION_NONE; break;
    case rs::distortion::modified_brown_conrady: intrinsics.model = RS2_DISTORTION_MODIFIED_BROWN_CONRADY; break;
    case rs::distortion::inverse_brown_conrady: intrinsics.model = RS2_DISTORTION_INVERSE_BROWN_CONRADY; break;
    default: throw std::runtime_error("Unsupported SDK1 depth distortion");
    }
    std::copy(calibration.coeffs, calibration.coeffs + 5, intrinsics.coeffs);
    rs2::software_device device(camera->get_name());
    auto sensor = device.add_sensor("SDK1 depth bridge");
    float units = camera->get_depth_scale();
    sensor.add_read_only_option(RS2_OPTION_DEPTH_UNITS, units);
    auto profile = sensor.add_video_stream({RS2_STREAM_DEPTH, 0, 1,
        intrinsics.width, intrinsics.height,
        camera->get_stream_framerate(rs::stream::depth), 2, RS2_FORMAT_Z16, intrinsics}, true);
    rs2::frame_queue queue(4);
    sensor.open(profile);
    sensor.start(queue);
    camera->set_frame_callback(rs::stream::depth, [sensor, profile, units](rs::frame frame) mutable
    {
        // SDK2's deleter only receives pixels, so copy into independently owned storage.
        const int stride = frame.get_stride(), height = frame.get_height();
        const auto video = profile.as<rs2::video_stream_profile>();
        if (stride <= 0 || height != video.height() || frame.get_width() != video.width()
            || frame.get_bpp() != 16 || frame.get_format() != rs::format::z16
            || static_cast<size_t>(stride) < static_cast<size_t>(video.width()) * 2
            || static_cast<size_t>(height) > std::numeric_limits<size_t>::max() / stride)
            return;
        auto pixels = new unsigned char[static_cast<size_t>(stride) * height];
        std::memcpy(pixels, frame.get_data(), static_cast<size_t>(stride) * height);
        sensor.on_video_frame({pixels, [](void * p) { delete[] static_cast<unsigned char *>(p); },
            stride, 2, frame.get_timestamp(), RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,
            static_cast<int>(frame.get_frame_number() & 0x7fffffff), profile.get(), units});
    });
    camera->start();
    try
    {
        rs2::pointcloud cloud;
        for (int i = 0; i < 60; ++i)
        {
            auto frame = queue.wait_for_frame(10000).as<rs2::depth_frame>();
            if (!frame || cloud.calculate(frame).size() != static_cast<size_t>(intrinsics.width) * intrinsics.height)
                throw std::runtime_error("SDK2 depth/point-cloud validation failed");
        }
    }
    catch (...) { camera->stop(); sensor.stop(); sensor.close(); throw; }
    camera->stop(); sensor.stop(); sensor.close();
    std::cout << "PASS: 60 SDK1 depth frames processed by SDK2 point-cloud API\n";
    return 0;
}
catch (std::exception const & error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
