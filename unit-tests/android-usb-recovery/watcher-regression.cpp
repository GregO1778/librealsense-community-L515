//#test:donotrun # Standalone native USB callback regression test; requires stub backend queries.
#include "../../src/android/device_watcher.h"
#include <iostream>
#include <stdexcept>
using namespace librealsense::platform;
namespace librealsense { namespace platform {
std::vector<uvc_device_info> query_uvc_devices_info(){return {};}
std::vector<hid_device_info> query_hid_devices_info(){return {};}
}}
int main(){try{int checks=0,events=0;auto require=[&](bool ok){if(!ok)throw std::runtime_error("USB callback was cleared by singleton access");++checks;};auto watcher=device_watcher_usbhost::instance();require(watcher->is_stopped());watcher->start([&](backend_device_group,backend_device_group){++events;});require(!watcher->is_stopped());require(device_watcher_usbhost::instance()==watcher);require(!watcher->is_stopped());device_watcher_usbhost::instance()->notify();require(events==1);device_watcher_usbhost::instance()->notify();require(events==2);watcher->stop();require(watcher->is_stopped());watcher->notify();require(events==2);watcher->start([&](backend_device_group,backend_device_group){events+=10;});device_watcher_usbhost::instance()->notify();require(events==12);watcher->stop();std::cout<<checks<<" native USB watcher regression checks passed\n";return 0;}catch(std::exception const&e){std::cerr<<e.what()<<'\n';return 1;}}
