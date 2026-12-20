// License: Apache 2.0.
#pragma once
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace rs_scan {
inline std::vector<float> read_scan_ply(std::string const&path,size_t maximum=60000){
 std::ifstream f(path);f.imbue(std::locale::classic());std::string line;if(!std::getline(f,line))throw std::runtime_error("Empty PLY file");if(!line.empty()&&line.back()=='\r')line.pop_back();if(line!="ply")throw std::runtime_error("Not a PLY file");size_t count=0;bool ascii=false,vertex=false,ended=false;std::vector<std::string> properties;
 for(int row=0;row<256&&std::getline(f,line);row++){std::istringstream s(line);std::string a,b,c;s>>a>>b>>c;if(a=="format"&&b=="ascii"&&c=="1.0")ascii=true;if(a=="element"){vertex=b=="vertex";if(vertex){count=std::stoull(c);if(count>5000000)throw std::runtime_error("PLY too large");}}if(vertex&&a=="property"){if(b=="list")throw std::runtime_error("Unsupported PLY property");properties.push_back(c);}if(a=="end_header"){ended=true;break;}}
 if(!ended||!ascii||maximum<1||maximum>60000||properties.size()>32)throw std::runtime_error("Expected ASCII PLY 1.0");auto index=[&](char const*name){auto i=std::find(properties.begin(),properties.end(),name);return i==properties.end()?-1:int(i-properties.begin());};int x=index("x"),y=index("y"),z=index("z"),r=index("red"),g=index("green"),b=index("blue"),flags=index("validity_flags"),observations=index("observation_count");if(x<0||y<0||z<0)throw std::runtime_error("Missing XYZ");
 std::vector<float> out;size_t stride=std::max<size_t>(1,(count+maximum-1)/maximum);for(size_t i=0;i<count;i++){if(!std::getline(f,line))throw std::runtime_error("Truncated PLY");if(i%stride)continue;std::istringstream s(line);std::vector<double> values(properties.size());for(auto &v:values){std::string text;if(!(s>>text))throw std::runtime_error("Truncated PLY row");size_t used;v=std::stod(text,&used);if(used!=text.size())throw std::runtime_error("Invalid PLY number");}if(flags>=0&&(!std::isfinite(values[flags])||values[flags]<0||values[flags]>65535))throw std::runtime_error("Invalid PLY flags");unsigned valid=flags<0?1:unsigned(values[flags]);if(!(valid&1)||!std::isfinite(values[x])||!std::isfinite(values[y])||!std::isfinite(values[z])||std::abs(values[x])>1e8||std::abs(values[y])>1e8||std::abs(values[z])>1e8)continue;out.insert(out.end(),{float(values[x]),float(values[y]),float(values[z])});if(r>=0&&g>=0&&b>=0&&(flags<0||(valid&2))){for(int k:{r,g,b}){double c=values[k];if(!std::isfinite(c)||c<0||c>255)throw std::runtime_error("Invalid RGB");out.push_back(float(c/255));}}else if(observations>=0&&std::isfinite(values[observations])){float confidence=std::max(0.f,std::min(1.f,float(values[observations]/6)));out.insert(out.end(),{1-confidence,.4f+.5f*confidence,.9f});}else out.insert(out.end(),{.65f,.8f,.95f});}return out;
}
}
