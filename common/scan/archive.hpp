// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
#include "session.hpp"
#include <cstdio>
#ifdef _WIN32
#include <io.h>
#else
#include <dirent.h>
#endif
namespace rs_scan {
inline std::vector<std::string> package_files(std::string const&root){std::vector<std::string> result;
#ifdef _WIN32
 _finddata_t item;intptr_t h=_findfirst((root+"/*").c_str(),&item);if(h==-1)throw std::runtime_error("Cannot list scan package");do{if(!(item.attrib&_A_SUBDIR))result.push_back(item.name);}while(_findnext(h,&item)==0);_findclose(h);
#else
 DIR*dir=opendir(root.c_str());if(!dir)throw std::runtime_error("Cannot list scan package");while(auto item=readdir(dir)){std::string n=item->d_name;if(n=="."||n=="..")continue;struct stat s{};if(lstat((root+"/"+n).c_str(),&s)==0&&S_ISREG(s.st_mode))result.push_back(n);}closedir(dir);
#endif
 std::sort(result.begin(),result.end());return result;}
inline void archive_tar(std::string const&root,std::string const&destination){
 struct stat existing{};if(stat(destination.c_str(),&existing)==0)throw std::runtime_error("Archive already exists; choose a new filename");auto files=package_files(root);auto out=file(destination,true);
 try{for(auto const&name:files){if(name.size()>99||name.find('/')!=std::string::npos||name.find('\\')!=std::string::npos)throw std::runtime_error("Unsupported archive filename");std::ifstream input(root+"/"+name,std::ios::binary);if(!input)throw std::runtime_error("Cannot read scan package file");input.seekg(0,std::ios::end);auto size=input.tellg();if(size<0||uint64_t(size)>077777777777ull)throw std::runtime_error("Scan file exceeds USTAR size limit");input.seekg(0);char header[512]{};std::memcpy(header,name.data(),name.size());std::snprintf(header+100,8,"%07o",0600);std::snprintf(header+108,8,"%07o",0);std::snprintf(header+116,8,"%07o",0);std::snprintf(header+124,12,"%011llo",static_cast<unsigned long long>(size));std::snprintf(header+136,12,"%011llo",static_cast<unsigned long long>(utc_ms()/1000));std::memset(header+148,' ',8);header[156]='0';std::memcpy(header+257,"ustar",5);std::memcpy(header+263,"00",2);unsigned sum=0;for(unsigned char c:header)sum+=c;std::snprintf(header+148,7,"%06o",sum);header[155]=' ';out.write(header,512);char buffer[65536];uint64_t remaining=uint64_t(size);while(remaining){auto n=std::min<uint64_t>(sizeof(buffer),remaining);input.read(buffer,n);if(uint64_t(input.gcount())!=n)throw std::runtime_error("Truncated scan package file");out.write(buffer,n);remaining-=n;}char padding[512]{};auto pad=(512-uint64_t(size)%512)%512;if(pad)out.write(padding,pad);}char end[1024]{};out.write(end,sizeof(end));out.close();}catch(...){try{out.close();}catch(...){}std::remove(destination.c_str());throw;}
}
}
