// License: Apache 2.0. See LICENSE in the repository root.
#pragma once
#include "session.hpp"
#include <functional>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Devices.Geolocation.h>
#pragma comment(lib,"windowsapp.lib")
#else
#include <fcntl.h>
#include <termios.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <poll.h>
#endif
namespace rs_scan {
class gnss_reader {
 std::shared_ptr<session> output_;std::atomic<bool>running_{false};std::thread thread_;std::mutex mutex_;std::string status_="Disabled";
 void status(std::string const&s){std::lock_guard<std::mutex>l(mutex_);status_=s;}
 void line(std::string const&raw,bool gpsd){
  if(!gpsd){output_->nmea(raw);return;}
  auto j=json::parse(raw,nullptr,false);if(j.is_discarded()||!j.is_object())return;
  json event={{"source","gpsd"},{"raw_gpsd",j}};
  if(j.value("class",std::string())=="TPV"){
   event["valid"]=j.value("mode",0)>=2&&j.contains("lat")&&j.contains("lon");
   if(event["valid"].get<bool>()){event["latitude_deg"]=j["lat"];event["longitude_deg"]=j["lon"];event["horizontal_crs"]="WGS84 as reported by gpsd";for(auto const&key:{"altHAE","altMSL","epx","epy","epv","time","device","status","mode"})if(j.contains(key))event[key]=j[key];if(j.contains("altHAE"))event["altitude_ellipsoid_m"]=j["altHAE"];if(j.contains("altMSL"))event["altitude_msl_m"]=j["altMSL"];}
  }output_->gnss(event);
 }
 void serial(std::string path,int baud){
#ifdef _WIN32
  if(path.compare(0,4,"\\\\.\\")!=0)path="\\\\.\\"+path;
  HANDLE fd=CreateFileA(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,0,nullptr);if(fd==INVALID_HANDLE_VALUE)throw std::runtime_error("Cannot open GNSS serial port");
  struct closer{HANDLE h;~closer(){CloseHandle(h);}}guard{fd};DCB config{};config.DCBlength=sizeof(config);if(!GetCommState(fd,&config))throw std::runtime_error("Cannot read serial configuration");config.BaudRate=baud;config.ByteSize=8;config.Parity=NOPARITY;config.StopBits=ONESTOPBIT;config.fBinary=TRUE;config.fOutxCtsFlow=FALSE;config.fOutxDsrFlow=FALSE;config.fDtrControl=DTR_CONTROL_ENABLE;config.fRtsControl=RTS_CONTROL_ENABLE;config.fOutX=config.fInX=FALSE;if(!SetCommState(fd,&config))throw std::runtime_error("Cannot configure GNSS serial port");COMMTIMEOUTS timeouts{};timeouts.ReadIntervalTimeout=MAXDWORD;timeouts.ReadTotalTimeoutConstant=100;SetCommTimeouts(fd,&timeouts);
#else
  int fd=open(path.c_str(),O_RDWR|O_NOCTTY|O_NONBLOCK);if(fd<0)throw std::runtime_error("Cannot open GNSS serial device; check device permissions");struct closer{int fd;~closer(){close(fd);}}guard{fd};termios config{};if(tcgetattr(fd,&config))throw std::runtime_error("Not a serial device");cfmakeraw(&config);speed_t speed;
  switch(baud){case 4800:speed=B4800;break;case 9600:speed=B9600;break;case 19200:speed=B19200;break;case 38400:speed=B38400;break;case 57600:speed=B57600;break;case 115200:speed=B115200;break;default:throw std::runtime_error("Unsupported baud rate");}cfsetispeed(&config,speed);cfsetospeed(&config,speed);config.c_cflag|=CLOCAL|CREAD;config.c_cflag&=~CSTOPB;config.c_cflag&=~PARENB;config.c_cflag&=~CRTSCTS;if(tcsetattr(fd,TCSANOW,&config))throw std::runtime_error("Cannot configure GNSS serial port");
#endif
  status("Serial receiver connected; waiting for NMEA");std::string pending;
  while(running_){char data[512];int count=0;
#ifdef _WIN32
   DWORD bytes=0;if(!ReadFile(fd,data,sizeof(data),&bytes,nullptr))throw std::runtime_error("GNSS serial read failed");count=int(bytes);
#else
   pollfd poller{fd,POLLIN,0};int ready=poll(&poller,1,100);if(ready<0)throw std::runtime_error("GNSS serial poll failed");if(!ready)continue;if(poller.revents&(POLLERR|POLLHUP|POLLNVAL))throw std::runtime_error("GNSS serial disconnected");count=int(read(fd,data,sizeof(data)));if(count<0)continue;
#endif
   for(int i=0;i<count;++i){if(data[i]=='\n'){line(pending,false);pending.clear();}else if(pending.size()<1024)pending+=data[i];else pending.clear();}
  }
 }
#ifndef _WIN32
 void gpsd(){
  int fd=socket(AF_INET,SOCK_STREAM,0);if(fd<0)throw std::runtime_error("Cannot create gpsd socket");struct closer{int fd;~closer(){close(fd);}}guard{fd};sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(2947);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  if(connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))<0)throw std::runtime_error("gpsd is not available on localhost:2947");std::string watch="?WATCH={\"enable\":true,\"json\":true};\n";if(send(fd,watch.data(),watch.size(),MSG_NOSIGNAL)<0)throw std::runtime_error("gpsd watch failed");status("gpsd connected; waiting for receiver fix");std::string pending;
  while(running_){pollfd p{fd,POLLIN,0};int ready=poll(&p,1,100);if(ready<0)throw std::runtime_error("gpsd poll failed");if(!ready)continue;char b[4096];int n=int(recv(fd,b,sizeof(b),0));if(n<=0)throw std::runtime_error("gpsd disconnected");for(int i=0;i<n;++i){if(b[i]=='\n'){line(pending,true);pending.clear();}else if(pending.size()<65536)pending+=b[i];else pending.clear();}}
 }
#else
 void builtin(){
  using namespace winrt::Windows::Devices::Geolocation;winrt::init_apartment(winrt::apartment_type::multi_threaded);Geolocator locator;locator.DesiredAccuracy(PositionAccuracy::High);status("Windows location; waiting for permission/fix");
  while(running_){try{auto position=locator.GetGeopositionAsync(std::chrono::seconds(0),std::chrono::seconds(2)).get();auto c=position.Coordinate();auto point=c.Point();auto p=point.Position();json fix={{"source","windows_location"},{"valid",c.PositionSource()==PositionSource::Satellite},{"latitude_deg",p.Latitude},{"longitude_deg",p.Longitude},{"altitude_m",p.Altitude},{"altitude_reference_enum",int(point.AltitudeReferenceSystem())},{"horizontal_accuracy_m",c.Accuracy()},{"position_source_enum",int(c.PositionSource())},{"satellite_source",c.PositionSource()==PositionSource::Satellite},{"horizontal_crs","WGS84 (Windows Geolocation)"}};auto reference=point.AltitudeReferenceSystem();if(reference==AltitudeReferenceSystem::Ellipsoid){fix["altitude_reference"]="WGS84 ellipsoid";fix["altitude_ellipsoid_m"]=p.Altitude;}else if(reference==AltitudeReferenceSystem::Geoid){fix["altitude_reference"]="geoid/MSL; model unspecified";fix["altitude_msl_m"]=p.Altitude;}else if(reference==AltitudeReferenceSystem::Terrain)fix["altitude_reference"]="above terrain";else if(reference==AltitudeReferenceSystem::Surface)fix["altitude_reference"]="above surface";else fix["altitude_reference"]="unspecified";fix["altitude_available"]=bool(c.Altitude());if(!c.Altitude()){fix.erase("altitude_m");fix.erase("altitude_ellipsoid_m");fix.erase("altitude_msl_m");}auto ticks=c.Timestamp().time_since_epoch().count();double sample_utc_ms=ticks/10000.0-11644473600000.0;fix["receiver_utc_ms"]=sample_utc_ms;fix["source_age_ms"]=std::max(0.0,utc_ms()-sample_utc_ms);if(c.AltitudeAccuracy())fix["vertical_accuracy_m"]=c.AltitudeAccuracy().Value();output_->gnss(fix);status(c.PositionSource()==PositionSource::Satellite?"Windows satellite fix":"Windows location fix (not confirmed GNSS)");}catch(winrt::hresult_error const&e){std::string message=winrt::to_string(e.message());status(message);output_->gnss({{"source","windows_location"},{"valid",false},{"error",message}});}for(int n=0;n<10&&running_;++n)std::this_thread::sleep_for(std::chrono::milliseconds(100));}
 }
#endif
public:
 gnss_reader(std::shared_ptr<session> output,std::string source,int baud=9600):output_(output){if(source.empty()||source=="none")return;running_=true;thread_=std::thread([this,source,baud]{try{
#ifdef _WIN32
  if(source=="builtin")builtin();else if(source=="gpsd")throw std::runtime_error("Use Windows built-in location or a serial port");else serial(source,baud);
#else
  if(source=="builtin"||source=="gpsd")gpsd();else serial(source,baud);
#endif
  }catch(std::exception const&e){status(e.what());output_->gnss({{"source","receiver_error"},{"valid",false},{"error",e.what()}});}
#ifdef _WIN32
 catch(winrt::hresult_error const&e){auto message=winrt::to_string(e.message());status(message);output_->gnss({{"source","receiver_error"},{"valid",false},{"error",message}});}
#endif
 catch(...){status("GNSS provider failed");try{output_->gnss({{"source","receiver_error"},{"valid",false}});}catch(...) {}}running_=false;});}
 ~gnss_reader(){stop();}void stop(){running_=false;if(thread_.joinable())thread_.join();}std::string status(){std::lock_guard<std::mutex>l(mutex_);return status_;}
};
}
