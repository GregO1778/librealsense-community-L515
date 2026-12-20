// License: Apache 2.0. See LICENSE file in root directory.
#include <librealsense2/rs.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

static void require(bool value, char const * message)
{
    if (!value) throw std::runtime_error(message);
}

static void check_playback(rs2::context & context, std::string const & bag, int count)
{
    rs2::config replay;
    replay.enable_device_from_file(bag, false);
    rs2::pipeline pipeline(context);
    auto profile = pipeline.start(replay);
    profile.get_device().as<rs2::playback>().set_real_time(false);
    rs2::align align(RS2_STREAM_COLOR);
    for (int i = 0; i < count; ++i)
    {
        auto frames = pipeline.wait_for_frames(10000);
        require(frames.get_depth_frame() && frames.get_color_frame()
                && frames.get_infrared_frame()
                && (frames.first_or_default(RS2_STREAM_CONFIDENCE) || frames.get_infrared_frame(2)),
                "Recorded streams missing");
        require(bool(align.process(frames).get_depth_frame()), "Recorded calibration/alignment failed");
    }
    pipeline.stop();
    std::cout << "PASS: " << count << " recorded camera frames and alignment\n";
}

int main(int argc, char ** argv)
{
    try
    {
        std::string serial, bag, playback, debug_log;
        int count = 60;
        bool list = false, high_resolution = false, d455 = false;
        for (int i = 1; i < argc; ++i)
        {
            std::string arg = argv[i];
            if (arg == "--d455") d455 = true;
            else if (arg == "--list") list = true;
            else if (arg == "--high-resolution") high_resolution = true;
            else if (arg == "--serial" && i + 1 < argc) serial = argv[++i];
            else if (arg == "--bag" && i + 1 < argc) bag = argv[++i];
            else if (arg == "--playback" && i + 1 < argc) playback = argv[++i];
            else if (arg == "--debug-log" && i + 1 < argc) debug_log = argv[++i];
            else if (arg == "--frames" && i + 1 < argc) count = std::stoi(argv[++i]);
            else throw std::runtime_error("Usage: l515-camera-check [--d455] [--list] [--serial SERIAL] [--frames N] [--high-resolution] [--bag NEWFILE.bag] [--playback FILE.bag]");
        }
        require(count > 0, "Frame count must be positive");
        require(bag.empty() || !std::ifstream(bag).good(), "Recording already exists; choose a new file");
        if (!debug_log.empty()) rs2::log_to_file(RS2_LOG_SEVERITY_DEBUG, debug_log.c_str());
        rs2::context context("{\"inherit\":false}");
        if (!playback.empty()) { check_playback(context, playback, count); return 0; }
        rs2::device selected;
        int matches = 0;
        auto devices = context.query_devices(d455 ? RS2_PRODUCT_LINE_D400 : RS2_PRODUCT_LINE_L500);
        for (auto device : devices)
        {
            auto pid = std::string(device.get_info(RS2_CAMERA_INFO_PRODUCT_ID));
            if (d455 && std::string(device.get_info(RS2_CAMERA_INFO_NAME)).find("D455") == std::string::npos) continue;
            if (!d455 && pid != "0b64" && pid != "0b3d" && pid != "0B64" && pid != "0B3D") continue;
            auto number = std::string(device.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER));
            std::cout << device.get_info(RS2_CAMERA_INFO_NAME) << " serial=" << number
                      << " firmware=" << device.get_info(RS2_CAMERA_INFO_FIRMWARE_VERSION) << '\n';
            if (serial.empty() || serial == number) { selected = device; ++matches; }
        }
        if (list) { std::cout << (d455 ? "D455 devices: " : "L515 devices: ") << matches << '\n'; return 0; }
        require(matches == 1, "Expected one selected camera; connect it or specify --serial");
        serial = selected.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER);
        auto scale = selected.first<rs2::depth_sensor>().get_depth_scale();
        require(std::isfinite(scale) && scale > 0, "Invalid depth scale");
        std::cout << "Depth scale: " << scale << '\n';
        int width = high_resolution ? (d455 ? 1280 : 1024) : 640;
        int height = high_resolution ? (d455 ? 720 : 768) : 480;
        unsigned long long valid_depth_samples = 0;
        {
            // Config caches the resolved recording device; release it before playback
            // so the writer closes the bag and writes its index.
            rs2::config config;
            config.enable_device(serial);
            config.enable_stream(RS2_STREAM_DEPTH, width, height, RS2_FORMAT_Z16, 30);
            config.enable_stream(RS2_STREAM_COLOR, 1280, 720, RS2_FORMAT_RGB8, 30);
            config.enable_stream(RS2_STREAM_INFRARED, d455 ? 1 : 0, width, height, RS2_FORMAT_Y8, 30);
            if (d455) config.enable_stream(RS2_STREAM_INFRARED, 2, width, height, RS2_FORMAT_Y8, 30);
            else config.enable_stream(RS2_STREAM_CONFIDENCE, width, height, RS2_FORMAT_RAW8, 30);
            if (!bag.empty()) config.enable_record_to_file(bag);
            rs2::pipeline pipeline(context);
            pipeline.start(config);
            rs2::align align(RS2_STREAM_COLOR);
            auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < count; ++i)
            {
                auto frames = pipeline.wait_for_frames(10000);
                auto depth = frames.get_depth_frame();
                auto confidence = frames.first_or_default(RS2_STREAM_CONFIDENCE).as<rs2::video_frame>();
                require(depth && frames.get_color_frame() && frames.get_infrared_frame(d455 ? 1 : 0)
                        && (d455 ? bool(frames.get_infrared_frame(2)) : bool(confidence)),
                        "Missing depth/color/IR/confidence frame");
                require(depth.get_width() == width && depth.get_height() == height, "Unexpected depth dimensions");
                if (!d455) require(confidence.get_width() == width && confidence.get_height() == height,
                        "Unexpected confidence dimensions");
                require(std::isfinite(depth.get_distance(width / 2, height / 2)), "Invalid depth value");
                auto samples = static_cast<uint16_t const *>(depth.get_data());
                for (int j = 0; j < width * height; j += 16)
                    if (samples[j]) ++valid_depth_samples;
                auto aligned = align.process(frames).get_depth_frame();
                require(aligned && aligned.get_width() == 1280 && aligned.get_height() == 720, "Alignment dimensions failed");
                rs2::pointcloud cloud;
                require(cloud.calculate(depth).size() == size_t(width * height), "Point cloud size failed");
            }
            pipeline.stop();
            double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::cout << "PASS: " << count << " depth/color/IR frames, point clouds and alignment in " << seconds << "s\n";
            std::cout << "Depth resolution: " << width << 'x' << height
                      << "; nonzero sampled depth pixels: " << valid_depth_samples << '\n';
        }
        require(valid_depth_samples > 0, "Depth frames contain no valid samples");
        if (!bag.empty())
        {
            check_playback(context, bag, std::min(count, 30));
        }
        rs2::config motion_config;
        motion_config.enable_device(serial);
        int accel_rate = 0, gyro_rate = 0;
        for (auto sensor : selected.query_sensors())
            for (auto profile : sensor.get_stream_profiles())
                if (profile.format() == RS2_FORMAT_MOTION_XYZ32F)
                {
                    if (profile.stream_type() == RS2_STREAM_ACCEL) accel_rate = profile.fps();
                    if (profile.stream_type() == RS2_STREAM_GYRO) gyro_rate = profile.fps();
                }
        require(accel_rate > 0 && gyro_rate > 0, "Missing motion profiles");
        std::cout << "Motion rates: accel=" << accel_rate << " gyro=" << gyro_rate << '\n';
        motion_config.enable_stream(RS2_STREAM_ACCEL, RS2_FORMAT_MOTION_XYZ32F, accel_rate);
        motion_config.enable_stream(RS2_STREAM_GYRO, RS2_FORMAT_MOTION_XYZ32F, gyro_rate);
        rs2::pipeline motion(context);
        motion.start(motion_config);
        std::set<rs2_stream> seen;
        for (int i = 0; i < 100 && seen.size() < 2; ++i)
            for (auto frame : motion.wait_for_frames(10000))
                if (auto sample = frame.as<rs2::motion_frame>())
                {
                    auto value = sample.get_motion_data();
                    require(std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z),
                            "Invalid motion sample");
                    seen.insert(frame.get_profile().stream_type());
                }
        motion.stop();
        require(seen.count(RS2_STREAM_ACCEL) && seen.count(RS2_STREAM_GYRO), "Missing IMU stream");
        std::cout << "PASS: accelerometer and gyroscope\n";
        return 0;
    }
    catch (std::exception const & error)
    {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
