// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
#include "metadata.hpp"
#include "reconstruction.hpp"
#include <librealsense2/rs.hpp>
#include <librealsense2/rsutil.h>
#include <fstream>
#include <algorithm>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <deque>
#include <map>
#include <atomic>
#include <memory>
#include <cstring>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif
namespace rs_scan {
inline void new_directory(std::string const &p) {
 if(p.empty())throw std::runtime_error("Choose an output directory");
#ifdef _WIN32
 int result=_mkdir(p.c_str());
#else
 int result=mkdir(p.c_str(),0700);
#endif
 if(result!=0)throw std::runtime_error("Output must be a NEW directory inside an existing writable folder: "+p);
}
inline std::ofstream file(std::string const &p,bool binary=false) { std::ofstream f(p,binary?std::ios::out|std::ios::binary:std::ios::out);f.imbue(std::locale::classic());f.exceptions(std::ios::badbit|std::ios::failbit);return f; }
inline void write_json(std::string const &p,json const&j) {auto f=file(p);f<<j.dump(2)<<'\n';}
inline json intrinsics_json(rs2_intrinsics const&i){return {{"width",i.width},{"height",i.height},{"fx",i.fx},{"fy",i.fy},{"ppx",i.ppx},{"ppy",i.ppy},{"distortion_model",rs2_distortion_to_string(i.model)},{"distortion_model_enum",static_cast<int>(i.model)},{"coefficients",std::vector<float>(i.coeffs,i.coeffs+5)}};}
inline json extrinsics_json(rs2_extrinsics const&e){return {{"rotation_column_major",std::vector<float>(e.rotation,e.rotation+9)},{"translation_m",std::vector<float>(e.translation,e.translation+3)},{"convention","target_point = R * source_point + translation"}};}
inline json device_json(rs2::device const&device){json j={{"manufacturer","RealSense"},{"sdk_version",RS2_API_VERSION_STR}};for(int k=0;k<RS2_CAMERA_INFO_COUNT;++k){auto key=static_cast<rs2_camera_info>(k);try{if(device.supports(key))j[rs2_camera_info_to_string(key)]=device.get_info(key);}catch(...) {}}return j;}
struct packet {
 bool export_sample=true;rs2::stream_profile profile;json info;std::vector<uint8_t> bytes;int width=0,height=0,stride=0,bpp=0;float depth_scale=0;rs2_intrinsics intrinsics{};std::vector<rs2::vertex> native_vertices;std::vector<uint8_t> labels;
};
inline json frame_info(rs2::frame const&f){
 auto p=f.get_profile();json j={{"profile_uid",p.unique_id()},{"stream",rs2_stream_to_string(p.stream_type())},{"stream_index",p.stream_index()},{"format",rs2_format_to_string(p.format())},{"frame_number",f.get_frame_number()},{"device_timestamp_ms",f.get_timestamp()},{"timestamp_domain",rs2_timestamp_domain_to_string(f.get_frame_timestamp_domain())},{"host_utc_ms",utc_ms()},{"host_monotonic_ms",monotonic_ms()},{"metadata",json::object()}};
 for(int k=0;k<RS2_FRAME_METADATA_COUNT;++k){auto key=static_cast<rs2_frame_metadata_value>(k);try{if(f.supports_frame_metadata(key))j["metadata"][rs2_frame_metadata_to_string(key)]=f.get_frame_metadata(key);}catch(...) {}}
 try{auto frame_copy=f;rs2::sensor s(std::shared_ptr<rs2_sensor>(frame_copy.get_sensor(),rs2_delete_sensor));json props=json::object();for(int k=0;k<RS2_CAMERA_INFO_COUNT;++k){auto key=static_cast<rs2_camera_info>(k);if(s.supports(key))props[rs2_camera_info_to_string(key)]=s.get_info(key);}j["sensor_info"]=props;}catch(std::exception const&e){j["sensor_info_error"]=e.what();}
 return j;
}
class session {
 std::string root_;json manifest_,profiles_=json::array(),extrinsics_=json::array();std::map<int,rs2::stream_profile> known_;std::map<int,double> last_video_;std::map<int,packet> textures_;
 std::mutex mutex_,gnss_mutex_;std::condition_variable wake_;std::deque<packet> queue_;size_t queue_bytes_=0;bool closing_=false;std::thread worker_;double interval_;std::atomic<uint64_t> saved_{0},dropped_{0},thinned_{0};std::string error_;json fix_=nullptr;std::ofstream events_,frames_;uint64_t ordinal_=0;
 bool reconstruct_=false;reconstruction::model model_;double last_tracking_=-1000;std::mutex model_snapshot_mutex_;std::vector<float> model_snapshot_;json model_status_=json::object();std::ofstream trajectory_;std::atomic<uint64_t> tracking_skipped_{0};
 void reconstruct(packet const&p){
  if(!reconstruct_||p.profile.stream_type()!=RS2_STREAM_DEPTH)return;
  if(p.native_vertices.empty()&&(p.profile.format()!=RS2_FORMAT_Z16||p.depth_scale<=0||p.intrinsics.model==RS2_DISTORTION_MODIFIED_BROWN_CONRADY))return;
  int w=p.width,h=p.height;
  auto point=[&](int x,int y){size_t i=size_t(y)*w+x;if(!p.native_vertices.empty()){auto const&q=p.native_vertices[i];if(!p.labels.empty()&&(p.labels[i]==RS2_POINT_CLOUD_LABEL_INVALID||p.labels[i]==RS2_POINT_CLOUD_LABEL_UNDEFINED))return reconstruction::vec{};return reconstruction::vec{q.x,q.y,q.z};}size_t off=size_t(y)*p.stride+x*2;if(off+1>=p.bytes.size())return reconstruction::vec{};unsigned d=p.bytes[off]+(unsigned(p.bytes[off+1])<<8);if(!d)return reconstruction::vec{};float pixel[2]={float(x),float(y)},xyz[3];rs2_deproject_pixel_to_point(xyz,&p.intrinsics,pixel,d*p.depth_scale);return reconstruction::vec{xyz[0],xyz[1],xyz[2]};};
  int step=std::max(2,int(std::sqrt(double(w)*h/4000.)));
  std::vector<reconstruction::sample> points;
  for(int y=0;y+step<h;y+=step)for(int x=0;x+step<w;x+=step){auto a=point(x,y),b=point(x+step,y),c=point(x,y+step);if(!reconstruction::finite(a)||!reconstruction::finite(b)||!reconstruction::finite(c)||a.z<.15||b.z<.15||c.z<.15||std::abs(b.z-a.z)>.035||std::abs(c.z-a.z)>.035)continue;auto n=reconstruction::unit(reconstruction::cross(b-a,c-a));if(reconstruction::dot(n,a)>0)n=n*-1;points.push_back({a,n});}
  bool accepted=model_.add(std::move(points),p.info["host_monotonic_ms"].get<double>(),p.profile.unique_id());
  json state={{"enabled",true},{"state",model_.state()},{"accepted_frames",model_.accepted()},{"rejected_frames",model_.rejected()},{"voxel_count",model_.voxels().size()},{"voxel_size_m",.012},{"capacity",300000},{"point_to_plane_rmse_m",model_.rms()},{"overlap_fraction",model_.overlap()},{"globally_positioned",false},{"accuracy_validated",false}};
  auto const&pose=model_.camera();trajectory_<<json({{"host_monotonic_ms",p.info["host_monotonic_ms"]},{"frame_number",p.info["frame_number"]},{"profile_uid",p.profile.unique_id()},{"accepted",accepted},{"state",model_.state()},{"camera_to_model",accepted?json({{"rotation_row_major",pose.r},{"translation_m",{pose.t.x,pose.t.y,pose.t.z}}}):json(nullptr)}}).dump()<<'\n';trajectory_.flush();
  auto snapshot=accepted?model_.snapshot():std::vector<float>{};std::lock_guard<std::mutex> lock(model_snapshot_mutex_);if(accepted)model_snapshot_=std::move(snapshot);model_status_=std::move(state);
 }
 void save_model(){if(!reconstruct_)return;auto f=file(root_+"/combined-model.ply");f<<"ply\nformat ascii 1.0\ncomment units meters\ncomment coordinates local_model_first_accepted_depth_frame\ncomment experimental_depth_odometry_no_loop_closure_no_gnss\ncomment original_RGB_intensity_classification_remain_in_frame_clouds\nelement vertex "<<model_.voxels().size()<<"\nproperty float x\nproperty float y\nproperty float z\nproperty float nx\nproperty float ny\nproperty float nz\nproperty uint observation_count\nend_header\n";f<<std::setprecision(9);for(auto const&item:model_.voxels()){auto const&v=item.second;f<<v.p.x<<' '<<v.p.y<<' '<<v.p.z<<' '<<v.n.x<<' '<<v.n.y<<' '<<v.n.z<<' '<<v.observations<<'\n';}f.close();write_json(root_+"/reconstruction.json",reconstruction_status());}
 json fix_snapshot(double when){std::lock_guard<std::mutex> l(gnss_mutex_);if(fix_.is_null())return nullptr;json f=fix_;double age=when-f.value("host_monotonic_ms",when);f["association_age_ms"]=age;f["usable_for_association"]=f.value("valid",false)&&age>=0&&age<=2000;return f;}
 void profile(packet const&p){
  auto id=p.profile.unique_id();if(known_.count(id))return;known_[id]=p.profile;
  json j={{"profile_uid",id},{"stream",rs2_stream_to_string(p.profile.stream_type())},{"format",rs2_format_to_string(p.profile.format())},{"index",p.profile.stream_index()},{"fps",p.profile.fps()},{"sensor_info",p.info.value("sensor_info",json::object())}};
  if(p.width&&p.native_vertices.empty()){j["intrinsics"]=intrinsics_json(p.intrinsics);j["stride_bytes"]=p.stride;j["bits_per_pixel"]=p.bpp;}
  if(p.depth_scale>0)j["depth_units_m_per_count"]=p.depth_scale;
  if(auto m=p.profile.as<rs2::motion_stream_profile>()){try{auto i=m.get_motion_intrinsics();json rows=json::array();for(auto const&r:i.data)rows.push_back(std::vector<float>(r,r+4));j["motion_intrinsics"]={{"data",rows},{"noise_variances",std::vector<float>(i.noise_variances,i.noise_variances+3)},{"bias_variances",std::vector<float>(i.bias_variances,i.bias_variances+3)}};}catch(std::exception const&e){j["motion_intrinsics_error"]=e.what();}}
  profiles_.push_back(j);
  for(auto const&kv:known_)if(kv.first!=id){try{auto e=p.profile.get_extrinsics_to(kv.second);extrinsics_.push_back({{"from_profile_uid",id},{"to_profile_uid",kv.first},{"transform",extrinsics_json(e)}});}catch(...) {}}
 }
 static bool sample(packet const&t,int x,int y,int&red,int&green,int&blue,int&intensity,bool&rgb,bool&ir){
  if(x<0||y<0||x>=t.width||y>=t.height)return false;auto format=t.profile.format();size_t off=size_t(y)*t.stride+size_t(x)*(t.bpp/8);if(off>=t.bytes.size())return false;
  auto b=t.bytes.data()+off;rgb=false;ir=false;
  if(format==RS2_FORMAT_RGB8||format==RS2_FORMAT_RGBA8){if(off+2>=t.bytes.size())return false;red=b[0];green=b[1];blue=b[2];rgb=true;}
  else if(format==RS2_FORMAT_BGR8||format==RS2_FORMAT_BGRA8){if(off+2>=t.bytes.size())return false;red=b[2];green=b[1];blue=b[0];rgb=true;}
  else if(format==RS2_FORMAT_Y8){intensity=b[0];ir=true;}
  else if(format==RS2_FORMAT_Y16){if(off+1>=t.bytes.size())return false;intensity=int(b[0])+(int(b[1])<<8);ir=true;}
  return rgb||ir;
 }
 void cloud(packet const&p,std::string const&stem,json &record){
  if(p.native_vertices.empty()&&(p.profile.format()!=RS2_FORMAT_Z16||p.depth_scale<=0)){record["cloud_unavailable_reason"]="Point clouds require calibrated Z16 depth with a positive depth scale";return;}
  if(p.native_vertices.empty()&&p.intrinsics.model==RS2_DISTORTION_MODIFIED_BROWN_CONRADY){record["cloud_unavailable_reason"]="This distortion model requires SDK conversion; raw samples/calibration retained";return;}
  int w=p.width,h=p.height;std::vector<rs2::vertex> v(size_t(w)*h);std::vector<uint8_t> valid(v.size());
  if(!p.native_vertices.empty()){v=p.native_vertices;for(size_t i=0;i<v.size();++i){auto &q=v[i];bool defined=std::isfinite(q.x)&&std::isfinite(q.y)&&std::isfinite(q.z);bool sentinel=!p.labels.empty()&&((q.x==404.f&&q.y==404.f&&q.z==404.f)||q.z>=65.5f||p.labels[i]==RS2_POINT_CLOUD_LABEL_UNDEFINED||p.labels[i]==RS2_POINT_CLOUD_LABEL_INVALID);valid[i]=defined&&q.z>0&&!sentinel;if(!defined)q={0,0,0};}}
  else for(int y=0;y<h;++y)for(int x=0;x<w;++x){size_t i=size_t(y)*w+x,off=size_t(y)*p.stride+x*2;if(off+1>=p.bytes.size())continue;unsigned d=unsigned(p.bytes[off])+(unsigned(p.bytes[off+1])<<8);if(!d)continue;float pixel[2]={float(x),float(y)},xyz[3];rs2_deproject_pixel_to_point(xyz,&p.intrinsics,pixel,d*p.depth_scale);if(!std::isfinite(xyz[0])||!std::isfinite(xyz[1])||!std::isfinite(xyz[2])||xyz[2]<=0)continue;v[i]={xyz[0],xyz[1],xyz[2]};valid[i]=1;}
  struct mapped_texture{packet const*p;rs2_extrinsics e;};std::vector<mapped_texture> maps;
  json sources=json::array();
  for(auto const&kv:textures_){auto const&t=kv.second;double host_delta=p.info["host_monotonic_ms"].get<double>()-t.info["host_monotonic_ms"].get<double>();if(std::abs(host_delta)>50)continue;
   if(t.intrinsics.model==RS2_DISTORTION_INVERSE_BROWN_CONRADY)continue;
   try{auto e=p.profile.get_extrinsics_to(t.profile);maps.push_back({&t,e});sources.push_back({{"profile_uid",kv.first},{"frame_number",t.info["frame_number"]},{"host_delta_ms",host_delta},{"synchronized",false},{"extrinsics_depth_to_image",extrinsics_json(e)}});}catch(...) {}}
  auto f=file(root_+"/"+stem+".ply");f<<"ply\nformat ascii 1.0\ncomment exporter RealSense_Scan_1.0.0 SDK_"<<RS2_API_VERSION_STR<<"\ncomment units meters\ncomment coordinates scanner_local optical_x_right_y_down_z_forward\ncomment frame_number "<<p.info["frame_number"].dump()<<" profile_uid "<<p.profile.unique_id()<<"\ncomment validity_flags bits XYZ=1 RGB=2 intensity=4 normal=8 classification=16\ncomment classification -1 means unmeasured\nelement vertex "<<v.size()<<"\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nproperty ushort intensity\nproperty float nx\nproperty float ny\nproperty float nz\nproperty int classification\nproperty uint validity_flags\nproperty uint pixel_index\nend_header\n";f<<std::setprecision(9);
  uint64_t good=0;
  for(size_t i=0;i<v.size();++i){auto const&a=v[i];unsigned flags=valid[i];int classification=p.labels.empty()?-1:int(p.labels[i]);if(classification>=RS2_POINT_CLOUD_LABEL_GROUND&&classification<RS2_POINT_CLOUD_LABEL_COUNT)flags|=16;int r=0,g=0,b=0,intensity=0;float nx=0,ny=0,nz=0;
   if(flags&1){++good;for(auto const&m:maps){float xyz[3]={a.x,a.y,a.z},target[3],pixel[2];rs2_transform_point_to_point(target,&m.e,xyz);if(target[2]<=0)continue;rs2_project_point_to_pixel(pixel,&m.p->intrinsics,target);if(!std::isfinite(pixel[0])||!std::isfinite(pixel[1])||pixel[0]<-.5f||pixel[1]<-.5f||pixel[0]>=m.p->width-.5f||pixel[1]>=m.p->height-.5f)continue;bool rgb=false,ir=false;int rr=0,gg=0,bb=0,ii=0;if(sample(*m.p,int(std::floor(pixel[0]+.5f)),int(std::floor(pixel[1]+.5f)),rr,gg,bb,ii,rgb,ir)){if(rgb&&!(flags&2)){r=rr;g=gg;b=bb;flags|=2;}if(ir&&!(flags&4)){intensity=ii;flags|=4;}}}
    size_t x=i%w,y=i/w;if(x+1<size_t(w)&&y+1<size_t(h)&&valid[i+1]&&valid[i+w]){auto const&vx=v[i+1];auto const&vy=v[i+w];float limit=.05f+.02f*a.z;if(std::abs(vx.z-a.z)<limit&&std::abs(vy.z-a.z)<limit){float ax=vx.x-a.x,ay=vx.y-a.y,az=vx.z-a.z,bx=vy.x-a.x,by=vy.y-a.y,bz=vy.z-a.z;nx=ay*bz-az*by;ny=az*bx-ax*bz;nz=ax*by-ay*bx;float length=std::sqrt(nx*nx+ny*ny+nz*nz);if(length>1e-12f){nx/=-length;ny/=-length;nz/=-length;flags|=8;}else nx=ny=nz=0;}}}
   f<<a.x<<' '<<a.y<<' '<<a.z<<' '<<r<<' '<<g<<' '<<b<<' '<<intensity<<' '<<nx<<' '<<ny<<' '<<nz<<' '<<classification<<' '<<flags<<' '<<i<<'\n';}
  record["point_cloud"]={{"path",stem+".ply"},{"format","PLY ASCII 1.0"},{"vertex_count",v.size()},{"valid_xyz_count",good},{"coordinates","scanner-local; no registration or positioning applied"},{"units","m"},{"image_sources",sources},{"normals","derived from neighboring valid depth samples; discontinuities rejected"},{"classification",p.labels.empty()?"not measured; -1 sentinel":"SDK rs2_point_cloud_label codes; not LAS classifications"}};
 }
 void process(packet const&p){
  reconstruct(p);if(!p.export_sample)return;
  profile(p);json record=p.info;std::ostringstream name;name<<"frame_"<<std::setw(8)<<std::setfill('0')<<++ordinal_;auto stem=name.str();
  if(!p.native_vertices.empty()){
   auto raw=file(root_+"/"+stem+".xyz32f.bin",true);raw.write(reinterpret_cast<char const*>(p.native_vertices.data()),p.native_vertices.size()*sizeof(rs2::vertex));record["raw_file"]=stem+".xyz32f.bin";record["raw_layout"]="packed little-endian IEEE754 float32 XYZ, meters";
   if(!p.labels.empty()){auto labels=file(root_+"/"+stem+".labels.u8.bin",true);labels.write(reinterpret_cast<char const*>(p.labels.data()),p.labels.size());record["classification_file"]=stem+".labels.u8.bin";json taxonomy=json::object();for(int label=0;label<RS2_POINT_CLOUD_LABEL_COUNT;++label)taxonomy[std::to_string(label)]=std::vector<std::string>{"UNKNOWN","UNDEFINED","INVALID","GROUND","NEAR_GROUND","OVERHEAD","ABOVE_CEILING_HEIGHT","GAP","MASKED","CLIFF","OBSTACLE","OBSTACLE_DANGER","OBSTACLE_WARNING"}[label];record["classification_taxonomy"]=taxonomy;}
   cloud(p,stem,record);
  }
  else if(p.width){
   auto f=file(root_+"/"+stem+".bin",true);f.write(reinterpret_cast<char const*>(p.bytes.data()),p.bytes.size());f.close();record["raw_file"]=stem+".bin";record["raw_bytes"]=p.bytes.size();record["raw_byte_order"]="little-endian for multi-byte SDK samples";record["width"]=p.width;record["height"]=p.height;record["stride_bytes"]=p.stride;record["bits_per_pixel"]=p.bpp;record["intrinsics"]=intrinsics_json(p.intrinsics);
   if(p.profile.stream_type()==RS2_STREAM_DEPTH){record["depth_units_m_per_count"]=p.depth_scale;cloud(p,stem,record);
    if(p.profile.format()==RS2_FORMAT_Z16){auto pgm=file(root_+"/"+stem+".pgm",true);pgm<<"P5\n"<<p.width<<' '<<p.height<<"\n65535\n";for(int y=0;y<p.height;++y)for(int x=0;x<p.width;++x){size_t off=size_t(y)*p.stride+x*2;if(off+1>=p.bytes.size())throw std::runtime_error("Truncated depth image");pgm.put(char(p.bytes[off+1]));pgm.put(char(p.bytes[off]));}record["depth_image"]={{"path",stem+".pgm"},{"format","PGM P5, 16-bit big-endian"},{"units","depth counts; multiply by depth_units_m_per_count"}};}
   }else if(p.profile.stream_type()==RS2_STREAM_COLOR||p.profile.stream_type()==RS2_STREAM_INFRARED){textures_[p.profile.unique_id()]=p;if(p.profile.format()==RS2_FORMAT_RGB8||p.profile.format()==RS2_FORMAT_BGR8||p.profile.format()==RS2_FORMAT_RGBA8||p.profile.format()==RS2_FORMAT_BGRA8){auto ppm=file(root_+"/"+stem+".ppm",true);ppm<<"P6\n"<<p.width<<' '<<p.height<<"\n255\n";for(int y=0;y<p.height;++y)for(int x=0;x<p.width;++x){int r=0,g=0,b=0,i=0;bool rgb=false,ir=false;sample(p,x,y,r,g,b,i,rgb,ir);ppm.put(char(r));ppm.put(char(g));ppm.put(char(b));}record["color_image"]=stem+".ppm";}}
  }
  else if(!p.bytes.empty()){auto raw=file(root_+"/"+stem+".bin",true);raw.write(reinterpret_cast<char const*>(p.bytes.data()),p.bytes.size());record["raw_file"]=stem+".bin";record["raw_bytes"]=p.bytes.size();}
  frames_<<record.dump()<<'\n';frames_.flush();++saved_;
 }
 void collect_nearby_images(packet const&depth){
  if(!depth.export_sample||depth.profile.stream_type()!=RS2_STREAM_DEPTH||!depth.width)return;
  double time=depth.info["host_monotonic_ms"].get<double>();bool fresh=false;
  for(auto const&kv:textures_)if(std::abs(kv.second.info["host_monotonic_ms"].get<double>()-time)<=50)fresh=true;
  std::vector<packet> images;
  {std::unique_lock<std::mutex>lock(mutex_);
   auto near=[time](packet const&p){auto kind=p.profile?p.profile.stream_type():RS2_STREAM_ANY;return p.width&&(kind==RS2_STREAM_COLOR||kind==RS2_STREAM_INFRARED)&&std::abs(p.info["host_monotonic_ms"].get<double>()-time)<=50;};
   if(!fresh)wake_.wait_for(lock,std::chrono::milliseconds(50),[&]{return closing_||std::any_of(queue_.begin(),queue_.end(),near);});
   for(auto i=queue_.begin();i!=queue_.end();){if(near(*i)){queue_bytes_-=i->bytes.size()+i->native_vertices.size()*sizeof(rs2::vertex)+i->labels.size();images.push_back(std::move(*i));i=queue_.erase(i);}else ++i;}
  }
  for(auto const&image:images)process(image);
 }
 void run(){for(;;){packet p;{std::unique_lock<std::mutex> l(mutex_);wake_.wait(l,[this]{return closing_||!queue_.empty();});if(queue_.empty()&&closing_)break;p=std::move(queue_.front());queue_bytes_-=p.bytes.size()+p.native_vertices.size()*sizeof(rs2::vertex)+p.labels.size();queue_.pop_front();}try{if(p.info.value("kind",std::string())=="gnss"){events_<<p.info.dump()<<'\n';events_.flush();}else {collect_nearby_images(p);process(p);}}catch(std::exception const&e){std::lock_guard<std::mutex>l(mutex_);error_=e.what();closing_=true;dropped_+=queue_.size();queue_.clear();queue_bytes_=0;break;}}
  try{save_model();if(reconstruct_)manifest_["reconstruction"]={{"model","combined-model.ply"},{"trajectory","trajectory.jsonl"},{"status","reconstruction.json"},{"method","experimental local depth point-to-plane ICP; no loop closure"},{"coordinate_scope","first accepted depth optical frame; local model; no GNSS transform"},{"voxel_size_m",.012},{"accuracy_validated",false}};manifest_["status"]=error_.empty()?"complete":"failed";manifest_["finished_host_utc_ms"]=utc_ms();manifest_["tracking_samples_skipped_for_backpressure"]=tracking_skipped_.load();manifest_["saved_frame_records"]=saved_.load();manifest_["queue_dropped_records"]=dropped_.load();manifest_["video_samples_skipped_by_rate_limit"]=thinned_.load();manifest_["error"]=error_.empty()?json(nullptr):json(error_);manifest_["stream_profiles"]=profiles_;manifest_["extrinsics"]=extrinsics_;write_json(root_+"/manifest.json",manifest_);}catch(std::exception const&e){std::lock_guard<std::mutex>l(mutex_);error_=e.what();}}
public:
 session(std::string const&root,json project=default_project(),double hz=1,json devices=json::array()):root_(root),interval_(1000/hz){
  if(!std::isfinite(hz)||hz<.1||hz>10)throw std::runtime_error("Scan rate must be 0.1 to 10 snapshots per second");project=validate_project(project);new_directory(root);
  manifest_={{"format","realsense-scan-package"},{"format_version","1.0.0"},{"software",{{"name","RealSense Scan Export"},{"version","1.0.0"},{"sdk_version",RS2_API_VERSION_STR}}},{"status","recording"},{"started_host_utc_ms",utc_ms()},{"scanner_devices",devices},{"project",project},{"geometry",{{"kind","organized per-depth-frame point clouds"},{"xyz_units","m"},{"coordinate_system","right-handed optical: X right, Y down, Z forward"},{"coordinate_scope","scanner-local per frame"},{"vertical_datum",nullptr},{"world_transform_applied",false},{"trajectory_estimated",false}}},{"accuracy",{{"required_accuracy_m",project["required_accuracy_m"]},{"achieved_accuracy_m",nullptr},{"validated",false}}},{"attributes",{{"RGB","when a calibrated supported color image is available; validity bit 2"},{"intensity","Y8/Y16 infrared digital counts when available; validity bit 4; not reflectance"},{"normals","derived; validity bit 8"},{"classification","native SDK point labels when supplied; otherwise -1 sentinel, validity bit 16 unset"},{"validity_flags","bit mask: XYZ=1 RGB=2 intensity=4 normal=8 classification=16"}}},{"synchronization",{{"association","host monotonic receive times; device clocks preserved separately"},{"gnss_max_age_ms",2000},{"image_max_host_delta_ms",50},{"hardware_synchronized",false}}},{"files",{{"frames","frames.jsonl"},{"gnss","gnss.jsonl"}}},{"video_snapshot_rate_hz",hz},{"raw_measurements","SDK-decoded native frames before Viewer host postprocessing; not proprietary sensor packets or factory calibration tables"}};
  reconstruct_=project.value("reconstruction",false);if(reconstruct_)trajectory_=file(root_+"/trajectory.jsonl");write_json(root_+"/manifest.json",manifest_);events_=file(root_+"/gnss.jsonl");frames_=file(root_+"/frames.jsonl");worker_=std::thread([this]{run();});
 }
 ~session(){try{stop();}catch(...) {}}
 void enqueue(rs2::frame const&f){
  if(!f)return;if(auto fs=f.as<rs2::frameset>()){for(auto const&part:fs){auto type=part.get_profile().stream_type();if(type==RS2_STREAM_COLOR||type==RS2_STREAM_INFRARED)enqueue(part);}for(auto const&part:fs){auto type=part.get_profile().stream_type();if(type!=RS2_STREAM_COLOR&&type!=RS2_STREAM_INFRARED)enqueue(part);}return;}
  auto profile=f.get_profile();auto video=f.as<rs2::video_frame>();double received=monotonic_ms();
  bool archival=true;{std::lock_guard<std::mutex>l(mutex_);if(closing_)return;if(video||f.is<rs2::points>()||f.is<rs2::labeled_points>()){auto i=last_video_.find(profile.unique_id());if(i!=last_video_.end()&&received-i->second<interval_){++thinned_;archival=false;}bool tracking=reconstruct_&&profile.stream_type()==RS2_STREAM_DEPTH&&received-last_tracking_>=100;if(tracking)last_tracking_=received;if(!archival&&!tracking)return;if(!archival&&queue_.size()>=4){++tracking_skipped_;return;}if(archival)last_video_[profile.unique_id()]=received;}if(queue_.size()>=1024||queue_bytes_+size_t(f.get_data_size())>64u*1024*1024){++dropped_;return;}}
  packet p;p.export_sample=archival;p.profile=profile;p.info=frame_info(f);p.info["host_monotonic_ms"]=received;p.info["gnss"]=fix_snapshot(received);
  if(auto labeled=f.as<rs2::labeled_points>()){size_t n=labeled.size();if(n>5000000)throw std::runtime_error("Native point cloud is too large");auto v=labeled.get_vertices();p.native_vertices.assign(v,v+n);auto labels=labeled.get_labels();p.labels.assign(labels,labels+n);p.width=int(labeled.get_width());p.height=int(labeled.get_height());if(size_t(p.width)*p.height!=n){p.width=int(n);p.height=1;}}
  else if(auto points=f.as<rs2::points>()){size_t n=points.size();if(n>5000000)throw std::runtime_error("Native point cloud is too large");auto v=points.get_vertices();p.native_vertices.assign(v,v+n);p.width=int(n);p.height=1;}
  else if(video){p.width=video.get_width();p.height=video.get_height();p.stride=video.get_stride_in_bytes();p.bpp=video.get_bits_per_pixel();p.intrinsics=profile.as<rs2::video_stream_profile>().get_intrinsics();auto ptr=static_cast<uint8_t const*>(f.get_data());size_t expected=size_t(p.height)*size_t(p.stride);if(p.width<=0||p.height<=0||p.stride<=0||p.bpp<=0||p.stride<(p.width*p.bpp+7)/8||expected>64u*1024*1024||(f.get_data_size()>0&&size_t(f.get_data_size())<expected))throw std::runtime_error("Invalid native image buffer layout");p.bytes.assign(ptr,ptr+expected);if(auto depth=f.as<rs2::depth_frame>())p.depth_scale=depth.get_units();}
  else if(auto motion=f.as<rs2::motion_frame>()){auto v=motion.get_motion_data();p.info["motion"]={{"xyz",{v.x,v.y,v.z}},{"units",profile.stream_type()==RS2_STREAM_ACCEL?"m/s^2":"rad/s"},{"coordinate_frame","stream optical/sensor frame; see extrinsics"}};}
  else if(auto pose=f.as<rs2::pose_frame>()){auto v=pose.get_pose_data();p.info["pose"]={{"translation_m",{v.translation.x,v.translation.y,v.translation.z}},{"quaternion_xyzw",{v.rotation.x,v.rotation.y,v.rotation.z,v.rotation.w}},{"velocity_m_per_s",{v.velocity.x,v.velocity.y,v.velocity.z}},{"angular_velocity_rad_per_s",{v.angular_velocity.x,v.angular_velocity.y,v.angular_velocity.z}},{"tracker_confidence",v.tracker_confidence},{"mapper_confidence",v.mapper_confidence},{"coordinate_frame","SDK pose reference frame; not applied to depth geometry"}};}
  else {auto ptr=static_cast<uint8_t const*>(f.get_data());p.bytes.assign(ptr,ptr+f.get_data_size());p.info["unsupported_payload_bytes"]=p.bytes.size();}
  {std::lock_guard<std::mutex>l(mutex_);if(closing_)return;size_t payload_bytes=p.bytes.size()+p.native_vertices.size()*sizeof(rs2::vertex)+p.labels.size();if(queue_.size()>=1024||queue_bytes_+payload_bytes>64u*1024*1024){++dropped_;return;}queue_bytes_+=payload_bytes;queue_.push_back(std::move(p));}wake_.notify_one();
 }
 void gnss(json sample){
  sample["kind"]="gnss";sample["host_utc_ms"]=utc_ms();sample["host_monotonic_ms"]=monotonic_ms();double age=sample.value("source_age_ms",0.0);if(!std::isfinite(age)||age<0)age=1e12;sample["host_monotonic_ms"]=sample["host_monotonic_ms"].get<double>()-age;
  if(sample.value("valid",false)){if(!sample.contains("latitude_deg")||!sample.contains("longitude_deg")||!sample["latitude_deg"].is_number()||!sample["longitude_deg"].is_number())sample["valid"]=false;else{double lat=sample["latitude_deg"],lon=sample["longitude_deg"];if(!std::isfinite(lat)||!std::isfinite(lon)||std::abs(lat)>90||std::abs(lon)>180)sample["valid"]=false;}}
  if(sample.contains("valid")&&(sample.value("checksum_valid",true)||sample.value("source",std::string())!="nmea")){std::lock_guard<std::mutex>l(gnss_mutex_);fix_=sample;}
  packet p;p.info=std::move(sample);{std::lock_guard<std::mutex>l(mutex_);if(closing_)return;if(queue_.size()>=1024){++dropped_;return;}queue_.push_back(std::move(p));}wake_.notify_one();
 }
 void nmea(std::string const&line){auto sample=parse_nmea(line);if(!sample.contains("sentence")||(sample["sentence"].get<std::string>().substr(2)!="GGA"&&sample["sentence"].get<std::string>().substr(2)!="RMC"))sample.erase("valid");gnss(sample);}
 void fail(std::string const&message){{std::lock_guard<std::mutex>l(mutex_);if(closing_)return;error_=message;closing_=true;}wake_.notify_all();}
 void stop(){ {std::lock_guard<std::mutex>l(mutex_);closing_=true;}wake_.notify_all();if(worker_.joinable())worker_.join();}
 std::vector<float> model_snapshot(){std::lock_guard<std::mutex> lock(model_snapshot_mutex_);return model_snapshot_;}
 json reconstruction_status(){std::lock_guard<std::mutex> lock(model_snapshot_mutex_);return model_status_;}
 json status(){std::lock_guard<std::mutex>l(mutex_);return {{"tracking_samples_skipped_for_backpressure",tracking_skipped_.load()},{"reconstruction",reconstruction_status()},{"path",root_},{"saved_records",saved_.load()},{"dropped_records",dropped_.load()},{"rate_limited_video_frames",thinned_.load()},{"closing",closing_},{"error",error_},{"queued_records",queue_.size()}};}
};
inline std::shared_ptr<session>&active_slot(){static std::shared_ptr<session>slot;return slot;}
inline std::shared_ptr<session> active(){return std::atomic_load(&active_slot());}
inline void set_active(std::shared_ptr<session> const&s){std::atomic_store(&active_slot(),s);}
inline void capture(rs2::frame const&f) noexcept {try{if(auto s=active())s->enqueue(f);}catch(std::exception const&e){try{if(auto s=active())s->fail(e.what());}catch(...) {}}}
}
