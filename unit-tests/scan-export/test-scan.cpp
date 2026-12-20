//#test:donotrun # Standalone fixture helper; requires arguments; exercised by tools/scan-export/standalone.
// License: Apache 2.0. See LICENSE in the repository root.
#include "../../common/scan/session.hpp"
#include "../../common/scan/archive.hpp"
#include <librealsense2/hpp/rs_internal.hpp>
#include <iostream>
int checks=0;void require(bool value,char const*message){if(!value)throw std::runtime_error(message);++checks;}
std::string sentence(std::string body){unsigned sum=0;for(unsigned char c:body)sum^=c;std::ostringstream s;s<<'$'<<body<<'*'<<std::uppercase<<std::hex<<std::setw(2)<<std::setfill('0')<<sum;return s.str();}
int main(int argc,char**argv){try{
 if(argc!=2)throw std::runtime_error("Provide a new synthetic output directory");std::string output=argv[1];
 auto gga=rs_scan::parse_nmea("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47");
 require(gga["valid"],"GGA fix");require(std::abs(gga["latitude_deg"].get<double>()-48.1173)<1e-8,"latitude conversion");require(std::abs(gga["altitude_ellipsoid_m"].get<double>()-592.3)<1e-8,"geoid separation sign");
 require(!rs_scan::parse_nmea("$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*00")["valid"].get<bool>(),"checksum rejection");
 auto nofix=rs_scan::parse_nmea(sentence("GNGGA,123520,4807.038,N,01131.000,E,0,00,9.9,0,M,0,M,,"));require(!nofix["valid"].get<bool>(),"no fix rejection");
 require(!rs_scan::parse_nmea(sentence("GNGGA,123520,9160.000,N,01131.000,E,1,08,0.9,0,M,0,M,,"))["valid"].get<bool>(),"coordinate validation");
 auto binary=rs_scan::parse_nmea(std::string("noise")+char(0xff));require(!binary["valid"].get<bool>()&&binary.contains("raw_nmea_hex"),"non-ASCII receiver data cannot establish a fix");require(!binary.dump().empty(),"non-ASCII receiver data cannot break JSON scan output");
 auto rmc=rs_scan::parse_nmea(sentence("GNRMC,123519,A,4807.038,N,01131.000,E,1.0,20.0,261126,,,A"));require(rmc["valid"],"RMC fix");require(!rmc.contains("altitude_msl_m"),"do not invent RMC altitude");
 auto project=rs_scan::default_project();project["required_accuracy_m"]=0.01;project["survey_control"]=rs_scan::json::array({{{"id","A"},{"xyz",{1,2,3}},{"units","m"},{"crs","test local"}}});project["known_distances"]=rs_scan::json::array({{{"from","A"},{"to","B"},{"distance_m",2.0}}});require(rs_scan::validate_project(project)["required_accuracy_m"]==0.01,"optional control metadata");
 bool rejected=false;try{auto p=project;p["required_accuracy_m"]=-1;rs_scan::validate_project(p);}catch(...){rejected=true;}require(rejected,"invalid accuracy rejection");
 rs2::software_device device;device.register_info(RS2_CAMERA_INFO_NAME,"Synthetic scan test device");device.register_info(RS2_CAMERA_INFO_SERIAL_NUMBER,"SYNTHETIC-NOT-HARDWARE");auto sensor=device.add_sensor("Synthetic scanner");
 rs2_intrinsics intr{};intr.width=3;intr.height=3;intr.fx=100;intr.fy=100;intr.ppx=1;intr.ppy=1;intr.model=RS2_DISTORTION_NONE;
 auto depth=sensor.add_video_stream({RS2_STREAM_DEPTH,0,10,3,3,30,2,RS2_FORMAT_Z16,intr});auto color=sensor.add_video_stream({RS2_STREAM_COLOR,0,20,3,3,30,3,RS2_FORMAT_RGB8,intr});rs2_extrinsics identity{};identity.rotation[0]=identity.rotation[4]=identity.rotation[8]=1;depth.register_extrinsics_to(color,identity);
 rs2_motion_device_intrinsic mi{};auto motion=sensor.add_motion_stream({RS2_STREAM_ACCEL,0,30,200,RS2_FORMAT_MOTION_XYZ32F,mi});depth.register_extrinsics_to(motion,identity);sensor.add_read_only_option(RS2_OPTION_DEPTH_UNITS,0.001f);
 auto recording=std::make_shared<rs_scan::session>(output,project,10,rs_scan::json::array({rs_scan::device_json(device)}));recording->gnss(gga);sensor.open(std::vector<rs2::stream_profile>{depth,color,motion});sensor.start([recording](rs2::frame f){recording->enqueue(f);});
 std::vector<uint16_t> pixels(9,1000);pixels[0]=0;std::vector<uint8_t> rgb(27);for(size_t i=0;i<rgb.size();i+=3){rgb[i]=200;rgb[i+1]=100;rgb[i+2]=50;}
 sensor.on_video_frame({rgb.data(),[](void*){},9,3,1000,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,1,color,0});sensor.on_video_frame({pixels.data(),[](void*){},6,2,1000,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,1,depth,.001f});
 float acceleration[3]={0,9.81f,0};sensor.on_motion_frame({acceleration,[](void*){},1000,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,1,motion});
 // Mutating the original image after enqueue must not change saved native bytes.
 rgb[0]=0;pixels[1]=123;
 std::this_thread::sleep_for(std::chrono::milliseconds(150));recording->gnss(nofix);sensor.on_video_frame({pixels.data(),[](void*){},6,2,1100,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,2,depth,.001f});
 recording->gnss(gga);std::this_thread::sleep_for(std::chrono::milliseconds(2100));sensor.on_video_frame({pixels.data(),[](void*){},6,2,3200,RS2_TIMESTAMP_DOMAIN_HARDWARE_CLOCK,3,depth,.001f});sensor.stop();sensor.close();recording->stop();require(recording->status()["error"]=="","synthetic recording completed");
 std::ifstream f(output+"/manifest.json");auto manifest=rs_scan::json::parse(std::string(std::istreambuf_iterator<char>(f),{}));require(manifest["status"]=="complete","completed manifest");require(manifest["geometry"]["world_transform_applied"]==false,"no invented world positioning");require(manifest["accuracy"]["achieved_accuracy_m"].is_null(),"no invented achieved accuracy");require(manifest["stream_profiles"].size()==3,"calibration profiles retained");
 require(manifest["extrinsics"].size()>=2,"extrinsics retained");rs_scan::archive_tar(output,output+".rscan.tar");rejected=false;try{rs_scan::archive_tar(output,output+".rscan.tar");}catch(...){rejected=true;}require(rejected,"archive overwrite refusal");
 rejected=false;try{rs_scan::session duplicate(output);}catch(...){rejected=true;}require(rejected,"existing scan directory refusal");std::cout<<rs_scan::json({{"native_checks_passed",checks},{"hardware_used",false},{"synthetic_package",output}}).dump(2)<<'\n';return 0;
 }catch(std::exception const&e){std::cerr<<"TEST FAILURE: "<<e.what()<<'\n';return 1;}}
