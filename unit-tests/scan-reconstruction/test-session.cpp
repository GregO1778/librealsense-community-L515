//#test:donotrun # Standalone fixture; run using tools/scan-export/standalone.
// License: Apache 2.0.
#include "../../common/scan/session.hpp"
#include <librealsense2/hpp/rs_internal.hpp>
#include <iostream>
#include "../../common/scan/inspection.hpp"
int main(int argc,char**argv){try{
 if(argc!=2)throw std::runtime_error("Provide new output directory");rs2::software_device device;auto sensor=device.add_sensor("Reconstruction fixture");rs2_intrinsics intr{};intr.width=120;intr.height=80;intr.fx=intr.fy=100;intr.ppx=60;intr.ppy=40;intr.model=RS2_DISTORTION_NONE;
 auto depth=sensor.add_video_stream({RS2_STREAM_DEPTH,0,10,120,80,30,2,RS2_FORMAT_Z16,intr});sensor.add_read_only_option(RS2_OPTION_DEPTH_UNITS,.001f);auto settings=rs_scan::default_project();settings["reconstruction"]=true;rs_scan::session session(argv[1],settings,.1);sensor.open(depth);sensor.start([&](rs2::frame f){session.enqueue(f);});
 std::vector<uint16_t> pixels(120*80);for(int y=0;y<80;y++)for(int x=0;x<120;x++)pixels[y*120+x]=uint16_t(1000+100*std::sin(x/12.)*std::cos(y/15.)+.01*x*y);
 for(int frame=0;frame<4;frame++){sensor.on_video_frame({pixels.data(),[](void*){},240,2,1000+frame*150.,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,frame+1,depth,.001f});std::this_thread::sleep_for(std::chrono::milliseconds(150));}
 sensor.stop();sensor.close();session.stop();auto status=session.status();if(status["error"]!="")throw std::runtime_error(status["error"].get<std::string>());
 if(status["saved_records"]!=1)throw std::runtime_error("Archival rate changed");if(status["reconstruction"]["accepted_frames"]!=4)throw std::runtime_error(status.dump());if(session.model_snapshot().empty())throw std::runtime_error("Empty native snapshot");
 std::ifstream file(std::string(argv[1])+"/manifest.json");auto manifest=rs_scan::json::parse(std::string(std::istreambuf_iterator<char>(file),{}));if(manifest["status"]!="complete"||!manifest.contains("reconstruction"))throw std::runtime_error("Missing model metadata");if(manifest["geometry"]["world_transform_applied"]!=false)throw std::runtime_error("Raw clouds relabeled");
 auto viewed=rs_scan::read_scan_ply(std::string(argv[1])+"/combined-model.ply");if(viewed.empty())throw std::runtime_error("Saved model cannot be inspected");auto raw=rs_scan::read_scan_ply(std::string(argv[1])+"/frame_00000001.ply");if(raw.empty())throw std::runtime_error("Original frame cannot be inspected");
 std::cout<<status.dump(2)<<"\n8 SDK frame integration checks passed\n";return 0;
 }catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}}
