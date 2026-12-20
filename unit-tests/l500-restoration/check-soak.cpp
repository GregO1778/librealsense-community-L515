// License: Apache 2.0. See LICENSE file in root directory.
#include <librealsense2/rs.hpp>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <unistd.h>
#endif
static void require(bool b, char const * s) { if (!b) throw std::runtime_error(s); }
static unsigned long long memory_bytes()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX p{};
    require(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&p), sizeof(p)) != 0, "Memory query failed");
    return p.PrivateUsage;
#else
    unsigned long long size=0, resident=0;
    std::ifstream in("/proc/self/statm"); in >> size >> resident;
    require(bool(in), "Memory query failed");
    return resident * sysconf(_SC_PAGESIZE);
#endif
}
struct stream_stats { unsigned long long last=0, unique=0, gaps=0; double timestamp=0; bool seen=false; };
int main(int argc, char ** argv)
{
    try {
        bool d455=false; int seconds=1800;
        for(int i=1;i<argc;++i) {
            std::string a=argv[i];
            if(a=="--d455") d455=true;
            else if(a=="--seconds-per-resolution" && i+1<argc) seconds=std::stoi(argv[++i]);
            else throw std::runtime_error("Usage: camera-soak-check [--d455] [--seconds-per-resolution N]");
        }
        require(seconds>0,"Duration must be positive");
        std::cout << std::unitbuf;
        rs2::context ctx("{\"inherit\":false}"); rs2::device device; int matches=0;
        for(auto d:ctx.query_devices(d455?RS2_PRODUCT_LINE_D400:RS2_PRODUCT_LINE_L500)) {
            std::string name=d.get_info(RS2_CAMERA_INFO_NAME);
            if(name.find(d455?"D455":"L515")==std::string::npos) continue;
            device=d; ++matches;
        }
        require(matches==1,"Expected one selected camera");
        std::string serial=device.get_info(RS2_CAMERA_INFO_SERIAL_NUMBER);
        std::cout << "Camera=" << device.get_info(RS2_CAMERA_INFO_NAME) << " serial=" << serial
                  << " firmware=" << device.get_info(RS2_CAMERA_INFO_FIRMWARE_VERSION)
                  << " usb=" << (device.supports(RS2_CAMERA_INFO_USB_TYPE_DESCRIPTOR)?device.get_info(RS2_CAMERA_INFO_USB_TYPE_DESCRIPTOR):"unknown") << " seconds_per_resolution=" << seconds << '\n';
        rs2::sensor imu; std::map<rs2_stream,rs2::stream_profile> profiles;
        for(auto sensor:device.query_sensors()) for(auto p:sensor.get_stream_profiles())
            if(p.format()==RS2_FORMAT_MOTION_XYZ32F) { imu=sensor; profiles[p.stream_type()]=p; }
        require(profiles.count(RS2_STREAM_ACCEL) && profiles.count(RS2_STREAM_GYRO),"Missing IMU profiles");
        std::atomic<unsigned long long> accel{0},gyro{0},bad_motion{0};
        imu.open(std::vector<rs2::stream_profile>{profiles.at(RS2_STREAM_ACCEL),profiles.at(RS2_STREAM_GYRO)});
        imu.start([&](rs2::frame f){
            try {
                auto m=f.as<rs2::motion_frame>(); if(!m) { ++bad_motion; return; }
                auto v=m.get_motion_data();
                if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)) ++bad_motion;
                if(f.get_profile().stream_type()==RS2_STREAM_ACCEL) ++accel;
                else if(f.get_profile().stream_type()==RS2_STREAM_GYRO) ++gyro;
            } catch(...) { ++bad_motion; }
        });
        for(int phase=0;phase<2;++phase) {
            int w=phase?(d455?1280:1024):640, h=phase?(d455?720:768):480;
            rs2::config cfg; cfg.enable_device(serial);
            cfg.enable_stream(RS2_STREAM_DEPTH,w,h,RS2_FORMAT_Z16,30);
            cfg.enable_stream(RS2_STREAM_COLOR,1280,720,RS2_FORMAT_RGB8,30);
            cfg.enable_stream(RS2_STREAM_INFRARED,d455?1:0,w,h,RS2_FORMAT_Y8,30);
            if(d455) cfg.enable_stream(RS2_STREAM_INFRARED,2,w,h,RS2_FORMAT_Y8,30);
            else cfg.enable_stream(RS2_STREAM_CONFIDENCE,w,h,RS2_FORMAT_RAW8,30);
            rs2::pipeline pipe(ctx); pipe.start(cfg); rs2::align align(RS2_STREAM_COLOR); rs2::pointcloud cloud;
            std::map<std::pair<int,int>,stream_stats> stats;
            unsigned long long frames=0, nonzero=0, warm_memory=0;
            // Exclude transport startup and auto-exposure warmup from sustained rate.
            for(int i=0;i<30;++i) pipe.wait_for_frames(10000);
            auto start=std::chrono::steady_clock::now(); double next_log=60;
            auto last_accel=accel.load(), last_gyro=gyro.load();
            std::cout << "START phase=" << phase << " resolution=" << w << 'x' << h << " memory_bytes=" << memory_bytes() << '\n';
            while(true) {
                double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                if(elapsed>=seconds) break;
                auto fs=pipe.wait_for_frames(10000); auto depth=fs.get_depth_frame();
                require(depth && fs.get_color_frame() && fs.get_infrared_frame(d455?1:0),"Missing image stream");
                require(d455?bool(fs.get_infrared_frame(2)):bool(fs.first_or_default(RS2_STREAM_CONFIDENCE)),"Missing auxiliary stream");
                require(depth.get_width()==w && depth.get_height()==h,"Depth size changed");
                for(auto f:fs) {
                    auto p=f.get_profile(); auto & s=stats[{int(p.stream_type()),p.stream_index()}];
                    auto n=f.get_frame_number(); auto t=f.get_timestamp(); require(std::isfinite(t),"Nonfinite timestamp");
                    if(s.seen && n==s.last) continue;
                    if(s.seen) { if(n<=s.last || t<s.timestamp) { std::cout << "COUNTER_ERROR type=" << int(p.stream_type()) << " index=" << p.stream_index() << " old_n=" << s.last << " new_n=" << n << " old_t=" << s.timestamp << " new_t=" << t << " domain=" << int(f.get_frame_timestamp_domain()) << '\n'; throw std::runtime_error("Frame counter or timestamp moved backwards"); } s.gaps+=n-s.last-1; }
                    s.last=n; s.timestamp=t; s.seen=true; ++s.unique;
                    if(p.stream_type()!=RS2_STREAM_COLOR) { auto v=f.as<rs2::video_frame>(); require(v && v.get_width()==w && v.get_height()==h,"Auxiliary dimensions changed"); }
                }
                if(frames%30==0) {
                    if(!d455) {
                        auto confidence=fs.first_or_default(RS2_STREAM_CONFIDENCE).as<rs2::video_frame>();
                        auto bytes=static_cast<uint8_t const *>(confidence.get_data());
                        for(int j=0;j<w*h;j+=16) require((bytes[j]&0x0f)==0,"Invalid expanded confidence pixel");
                    }
                    auto aligned=align.process(fs).get_depth_frame(); require(aligned && aligned.get_width()==1280 && aligned.get_height()==720,"Alignment failed");
                    require(cloud.calculate(depth).size()==size_t(w*h),"Point cloud size failed");
                    auto data=static_cast<uint16_t const*>(depth.get_data());
                    for(int j=0;j<w*h;j+=16) if(data[j]) ++nonzero;
                }
                ++frames; require(bad_motion.load()==0,"Invalid IMU data");
                elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
                if(elapsed>=next_log) {
                    require(accel.load()>last_accel && gyro.load()>last_gyro,"IMU stream stalled");
                    last_accel=accel.load(); last_gyro=gyro.load();
                    auto memory=memory_bytes(); if(!warm_memory) warm_memory=memory;
                    std::cout << "HEALTH phase=" << phase << " elapsed=" << elapsed << " frames=" << frames << " fps=" << frames/elapsed
                              << " accel=" << last_accel << " gyro=" << last_gyro << " memory_bytes=" << memory << '\n';
                    next_log+=60;
                }
            }
            double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(); pipe.stop();
            require(nonzero>0,"No valid depth samples"); require(accel.load()>last_accel && gyro.load()>last_gyro,"IMU stream stalled at end");
            std::cout << "RATE phase=" << phase << " elapsed=" << elapsed << " frames=" << frames << " fps=" << frames/elapsed << '\n';
            require(frames/elapsed>=20,"Sustained image delivery below 20 frames/s");
            auto memory=memory_bytes();
            if(warm_memory) require(memory<=warm_memory+128ULL*1024*1024,"Memory grew over 128 MiB after warmup");
            std::cout << "PASS phase=" << phase << " elapsed=" << elapsed << " frames=" << frames << " fps=" << frames/elapsed
                      << " nonzero_samples=" << nonzero << " memory_bytes=" << memory << " warm_memory_bytes=" << warm_memory << '\n';
            for(auto const & entry:stats) std::cout << "STREAM type=" << entry.first.first << " index=" << entry.first.second
                << " unique=" << entry.second.unique << " counter_gaps=" << entry.second.gaps << '\n';
        }
        imu.stop(); imu.close(); require(bad_motion.load()==0,"Invalid IMU data");
        std::cout << "PASS: soak completed; accel=" << accel << " gyro=" << gyro << " invalid_motion=" << bad_motion << '\n';
        return 0;
    } catch(std::exception const & e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
}
