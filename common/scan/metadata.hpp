// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
#ifndef JSON_NO_IO
#define JSON_NO_IO
#endif
#include <nlohmann/json.hpp>
#include <chrono>
#include <cmath>
#include <sstream>
#include <iomanip>
#include <locale>
#include <vector>
#include <stdexcept>
namespace rs_scan {
using json = nlohmann::json;
inline double monotonic_ms() { return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline double utc_ms() { return std::chrono::duration<double,std::milli>(std::chrono::system_clock::now().time_since_epoch()).count(); }
inline double number(std::string const &s) { size_t n=0;double x=std::stod(s,&n);if(n!=s.size()||!std::isfinite(x))throw std::runtime_error("Invalid numeric field");return x; }
inline double degrees(std::string const &s,std::string const &hem,bool lat) {
 double v=number(s),d=std::floor(v/100),m=v-d*100;
 if(v<0||m>=60||d>(lat?90:180)||((d==(lat?90:180))&&m!=0)|| (hem!=(lat?"N":"E")&&hem!=(lat?"S":"W")))throw std::runtime_error("Invalid GNSS coordinate");
 return (d+m/60)*(hem=="S"||hem=="W"?-1:1);
}
inline json parse_nmea(std::string line) {
 while(!line.empty()&&(line.back()=='\r'||line.back()=='\n'))line.pop_back();
 bool non_ascii=false;for(unsigned char c:line)non_ascii=non_ascii||c>=128;
 if(non_ascii){std::ostringstream hex;hex<<std::hex<<std::setfill('0');for(unsigned char c:line)hex<<std::setw(2)<<unsigned(c);return {{"raw_nmea",nullptr},{"raw_nmea_hex",hex.str()},{"raw_encoding","non-ASCII receiver bytes preserved as hex"},{"checksum_valid",false},{"valid",false},{"source","nmea"}};}
 json out={{"raw_nmea",line},{"checksum_valid",false},{"valid",false},{"source","nmea"}};
 if(line.size()<10||line.size()>1024||line[0]!='$')return out;
 auto star=line.find('*');if(star==std::string::npos||star+3!=line.size())return out;
 unsigned sum=0;for(size_t i=1;i<star;++i)sum^=static_cast<unsigned char>(line[i]);
 try { size_t n=0;unsigned expected=std::stoul(line.substr(star+1),&n,16);if(n!=2||sum!=expected)return out; } catch(...) {return out;}
 out["checksum_valid"]=true;std::vector<std::string> f;std::stringstream input(line.substr(1,star-1));std::string s;
 while(std::getline(input,s,','))f.push_back(s);if(line[star-1]==',')f.push_back("");
 if(f.empty()||f[0].size()!=5)return out;out["sentence"]=f[0];std::string type=f[0].substr(2);
 try {
  if(type=="GGA"&&f.size()>=15){
   out["receiver_utc_time"]=f[1];int q=static_cast<int>(number(f[6]));out["fix_quality"]=q;
   if(!f[7].empty())out["satellites"]=number(f[7]);if(!f[8].empty())out["hdop"]=number(f[8]);
   if(q<1||q>8)return out;
   out["latitude_deg"]=degrees(f[2],f[3],true);out["longitude_deg"]=degrees(f[4],f[5],false);
   if(!f[9].empty()&&f[10]=="M")out["altitude_msl_m"]=number(f[9]);
   if(!f[11].empty()&&f[12]=="M")out["geoid_separation_m"]=number(f[11]);
   if(out.contains("altitude_msl_m")&&out.contains("geoid_separation_m"))out["altitude_ellipsoid_m"]=out["altitude_msl_m"].get<double>()+out["geoid_separation_m"].get<double>();
   out["vertical_datum"]="receiver MSL/geoid; model unspecified";out["horizontal_crs"]="receiver datum unspecified; configure receiver/project";out["valid"]=true;
  } else if(type=="RMC"&&f.size()>=10){
   out["receiver_utc_time"]=f[1];out["receiver_date_ddmmyy"]=f[9];
   if(f[2]!="A"||(f.size()>12&&f[12]=="N"))return out;
   out["latitude_deg"]=degrees(f[3],f[4],true);out["longitude_deg"]=degrees(f[5],f[6],false);
   if(!f[7].empty())out["speed_knots"]=number(f[7]);if(!f[8].empty())out["course_over_ground_deg"]=number(f[8]);
   out["horizontal_crs"]="receiver datum unspecified; configure receiver/project";out["valid"]=true;
  }
 } catch(std::exception const&e){out["valid"]=false;out["parse_error"]=e.what();}
 return out;
}
inline json default_project() { return {{"name","Untitled scan"},{"horizontal_crs",nullptr},{"vertical_datum",nullptr},{"required_accuracy_m",nullptr},{"survey_control",json::array()},{"known_distances",json::array()},{"rig",{{"camera_to_gnss_antenna_m",nullptr},{"camera_to_device_transform",nullptr}}}}; }
inline json validate_project(json j) {
 if(!j.is_object())throw std::runtime_error("Project settings must be a JSON object");
 json d=default_project();d.update(j);if(d.contains("reconstruction")&&!d["reconstruction"].is_boolean())throw std::runtime_error("reconstruction must be true or false");
 if(!d["name"].is_string()||d["name"].get<std::string>().size()>1024)throw std::runtime_error("Invalid project name");
 for(auto key:{"horizontal_crs","vertical_datum"})if(!d[key].is_null()&&!d[key].is_string())throw std::runtime_error("CRS and datum must be text or null");
 if(!d["required_accuracy_m"].is_null()&&(!d["required_accuracy_m"].is_number()||!std::isfinite(d["required_accuracy_m"].get<double>())||d["required_accuracy_m"].get<double>()<=0))throw std::runtime_error("Required accuracy must be positive meters or null");
 for(auto key:{"survey_control","known_distances"})if(!d[key].is_array())throw std::runtime_error("Control points/distances must be arrays");
 for(auto const &c:d["survey_control"]){
  if(!c.is_object()||!c.contains("id")||!c["id"].is_string()||!c.contains("xyz")||!c["xyz"].is_array()||c["xyz"].size()!=3||!c.contains("units")||!c["units"].is_string()||!c.contains("crs")||!c["crs"].is_string())throw std::runtime_error("Each control point needs id, xyz[3], units and crs");
  for(auto const &v:c["xyz"])if(!v.is_number()||!std::isfinite(v.get<double>()))throw std::runtime_error("Control coordinates must be finite");
 }
 for(auto const &v:d["known_distances"])if(!v.is_object()||!v.contains("from")||!v.contains("to")||!v.contains("distance_m")||!v["distance_m"].is_number()||!std::isfinite(v["distance_m"].get<double>())||v["distance_m"].get<double>()<=0)throw std::runtime_error("Known distances need from/to IDs and positive distance_m");
 return d;
}
}
