#include "../../../common/scan/atlascan_exchange.hpp"
#include "../../../common/scan/loop_closure.hpp"
// License: Apache 2.0. See LICENSE in the repository root.
#include "../../../common/scan/session.hpp"
#include <jni.h>
#include <codecvt>
namespace {
std::string text(JNIEnv*env,jstring s){if(!s)return {};auto chars=env->GetStringChars(s,nullptr);if(!chars)throw std::runtime_error("Cannot read Java string");std::u16string value(reinterpret_cast<char16_t const*>(chars),env->GetStringLength(s));env->ReleaseStringChars(s,chars);return std::wstring_convert<std::codecvt_utf8_utf16<char16_t>,char16_t>{}.to_bytes(value);}
void error(JNIEnv*env,std::exception const&e){env->ThrowNew(env->FindClass("java/lang/IllegalStateException"),e.what());}
rs_scan::session* cast(jlong value){if(!value)throw std::runtime_error("Scan session is closed");return reinterpret_cast<rs_scan::session*>(value);}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_intel_realsense_librealsense_ScanSession_nCreate(JNIEnv*env,jclass,jstring folder,jstring project,jdouble rate,jlong device){try{
 rs_scan::json devices=rs_scan::json::array();if(device){auto d=reinterpret_cast<rs2_device*>(device);rs_scan::json info={{"manufacturer","RealSense"}};for(int n=0;n<RS2_CAMERA_INFO_COUNT;++n){rs2_error*e=nullptr;auto key=static_cast<rs2_camera_info>(n);int supported=rs2_supports_device_info(d,key,&e);if(e){rs2_free_error(e);continue;}if(supported){char const*value=rs2_get_device_info(d,key,&e);if(!e&&value)info[rs2_camera_info_to_string(key)]=value;else if(e)rs2_free_error(e);}}devices.push_back(info);}
 auto settings=text(env,project);return reinterpret_cast<jlong>(new rs_scan::session(text(env,folder),settings.empty()?rs_scan::default_project():rs_scan::json::parse(settings),rate,devices));
 }catch(std::exception const&e){error(env,e);return 0;}}
extern "C" JNIEXPORT void JNICALL Java_com_intel_realsense_librealsense_ScanSession_nFrame(JNIEnv*env,jclass,jlong session,jlong frame){try{rs2_error*e=nullptr;rs2_frame_add_ref(reinterpret_cast<rs2_frame*>(frame),&e);if(e){std::string message=rs2_get_error_message(e);rs2_free_error(e);throw std::runtime_error(message);}rs2::frame owned(reinterpret_cast<rs2_frame*>(frame));cast(session)->enqueue(owned);}catch(std::exception const&e){if(session)cast(session)->fail(e.what());error(env,e);}}
extern "C" JNIEXPORT void JNICALL Java_com_intel_realsense_librealsense_ScanSession_nNmea(JNIEnv*env,jclass,jlong session,jstring line){try{cast(session)->nmea(text(env,line));}catch(std::exception const&e){error(env,e);}}
extern "C" JNIEXPORT void JNICALL Java_com_intel_realsense_librealsense_ScanSession_nLocation(JNIEnv*env,jclass,jlong session,jstring location){try{cast(session)->gnss(rs_scan::json::parse(text(env,location)));}catch(std::exception const&e){error(env,e);}}
extern "C" JNIEXPORT jstring JNICALL Java_com_intel_realsense_librealsense_ScanSession_nStatus(JNIEnv*env,jclass,jlong session){try{return env->NewStringUTF(cast(session)->status().dump(-1,' ',true).c_str());}catch(std::exception const&e){error(env,e);return nullptr;}}
extern "C" JNIEXPORT void JNICALL Java_com_intel_realsense_librealsense_ScanSession_nStop(JNIEnv*env,jclass,jlong session){try{cast(session)->stop();}catch(std::exception const&e){error(env,e);}}
extern "C" JNIEXPORT void JNICALL Java_com_intel_realsense_librealsense_ScanSession_nDelete(JNIEnv*,jclass,jlong session){delete reinterpret_cast<rs_scan::session*>(session);}

extern "C" JNIEXPORT jfloatArray JNICALL Java_com_intel_realsense_librealsense_ScanSession_nModel(JNIEnv*env,jclass,jlong session){try{auto points=cast(session)->model_snapshot();auto out=env->NewFloatArray(jsize(points.size()));if(out&&!points.empty())env->SetFloatArrayRegion(out,0,jsize(points.size()),points.data());return out;}catch(std::exception const&e){error(env,e);return nullptr;}}

extern "C" JNIEXPORT jstring JNICALL Java_com_intel_realsense_librealsense_ScanSession_nCorrectLoops(JNIEnv*env,jclass,jstring folder){try{return env->NewStringUTF(rs_scan::closure::correct_scan(text(env,folder)).dump(-1,' ',true).c_str());}catch(std::exception const&e){error(env,e);return nullptr;}}

extern "C" JNIEXPORT jstring JNICALL Java_com_intel_realsense_librealsense_ScanSession_nPrepareAtlascan(JNIEnv*env,jclass,jstring folder){try{return env->NewStringUTF(rs_scan::atlascan::prepare(text(env,folder)).dump(-1,' ',true).c_str());}catch(std::exception const&e){error(env,e);return nullptr;}}
