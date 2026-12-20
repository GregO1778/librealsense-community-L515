#!/usr/bin/env python3
"""Build both Android ABIs from source, tests, AAR, APK and CLI archive."""
import argparse, base64, json, os, pathlib, shutil, subprocess, sys, zipfile
from licenses import collect_licenses
ROOT=pathlib.Path(__file__).resolve().parents[2]
def run(*args,**kw):
 print('+',' '.join(map(str,args)),flush=True);subprocess.run(list(map(str,args)),check=True,**kw)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--build-dir',type=pathlib.Path,required=True);ap.add_argument('--output-dir',type=pathlib.Path,required=True);ap.add_argument('--version',default='2.59.2-scan.1.5');ap.add_argument('--version-code',type=int,default=12);ap.add_argument('--jobs',default='2');a=ap.parse_args()
 b=a.build_dir.resolve();out=a.output_dir.resolve();b.mkdir(parents=True,exist_ok=True);out.mkdir(parents=True,exist_ok=True)
 sdk=pathlib.Path(os.environ.get('ANDROID_SDK_ROOT',os.environ.get('ANDROID_HOME','')));ndk=sdk/'ndk/28.0.13004108';host='windows-x86_64' if os.name=='nt' else 'linux-x86_64';toolchain=ndk/'toolchains/llvm/prebuilt'/host
 native=b/'jni';console=b/'console'
 for abi,triple in [('arm64-v8a','aarch64-linux-android'),('x86_64','x86_64-linux-android')]:
  core=b/'native'/abi;dest=native/abi;dest.mkdir(parents=True,exist_ok=True)
  flags=['-G','Ninja',f'-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake','-DCMAKE_BUILD_TYPE=Release',f'-DANDROID_ABI={abi}','-DANDROID_PLATFORM=android-24','-DANDROID_STL=c++_shared','-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON','-DBUILD_SHARED_LIBS=ON','-DFORCE_RSUSB_BACKEND=ON','-DBUILD_EXAMPLES=OFF','-DBUILD_GRAPHICAL_EXAMPLES=OFF','-DBUILD_TOOLS=ON','-DBUILD_GLSL_EXTENSIONS=OFF','-DBUILD_WITH_DDS=OFF','-DBUILD_WITH_TM2=ON','-DBUILD_LEGACY_SDK1=OFF','-DCHECK_FOR_UPDATES=OFF','-DENABLE_AI_ASSISTANT=OFF','-DENABLE_STATS=OFF','-DBUILD_WITH_CPU_EXTENSIONS=OFF']
  if shutil.which('ccache'):flags+=['-DCMAKE_C_COMPILER_LAUNCHER=ccache','-DCMAKE_CXX_COMPILER_LAUNCHER=ccache']
  run('cmake','-S',ROOT,'-B',core,*flags);run('cmake','--build',core,'--parallel',a.jobs)
  library=next(core.rglob('librealsense2.so'));shutil.copy2(library,dest/'librealsense2.so')
  extension=b/'scan'/abi
  run('cmake','-S',ROOT/'wrappers/android/scan','-B',extension,'-G','Ninja',f'-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake','-DCMAKE_BUILD_TYPE=Release',f'-DANDROID_ABI={abi}','-DANDROID_PLATFORM=android-24','-DANDROID_STL=c++_shared','-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON',f'-DSCAN_SDK_LIBRARY={library}',f'-DSCAN_JSON_INCLUDE={core}/third-party/json/include')
  run('cmake','--build',extension,'--parallel',a.jobs);shutil.copy2(extension/'librealsense-scan.so',dest/'librealsense-scan.so')
  shutil.copy2(toolchain/'sysroot/usr/lib'/triple/'libc++_shared.so',dest/'libc++_shared.so')
  for lib in dest.glob('*.so'):run(toolchain/'bin'/('llvm-strip.exe' if os.name=='nt' else 'llvm-strip'),'--strip-unneeded',lib)
  cli=b/'cli'/abi
  utils=next(core.rglob('librsutils.a'))
  run('cmake','-S',ROOT/'scripts/release/android-tools','-B',cli,'-G','Ninja',f'-DCMAKE_TOOLCHAIN_FILE={ndk}/build/cmake/android.toolchain.cmake','-DCMAKE_BUILD_TYPE=Release',f'-DANDROID_ABI={abi}','-DANDROID_PLATFORM=android-24','-DANDROID_STL=c++_shared','-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON',f'-DSDK_LIBRARY={library}',f'-DRSUTILS_LIBRARY={utils}',f'-DJSON_INCLUDE={core}/third-party/json/include')
  run('cmake','--build',cli,'--parallel',a.jobs)
  bindir=console/abi/'bin';bindir.mkdir(parents=True,exist_ok=True)
  for name in ['rs-enumerate-devices','rs-terminal','rs-fw-update','rs-scan-export','rs-scan-loop-close','rs-scan-atlascan-export']:
   candidates=[p for p in cli.rglob(name) if p.is_file()]
   if not candidates:raise FileNotFoundError('Missing Android CLI '+name)
   shutil.copy2(candidates[0],bindir/name)
  shutil.copytree(dest,console/abi/'lib',dirs_exist_ok=True)
 init=b/'build-location.gradle';init.write_text("allprojects { layout.buildDirectory.set(file('"+(b/'gradle').as_posix()+"/' + project.path.replace(':','_'))) }\n".replace('\\n','\n'))
 run('gradle','-p',ROOT/'wrappers/android','--init-script',init,'--project-cache-dir',b/'gradle-cache',f'-PscanSdkPrebuiltDir={native}',f'-PcommunityVersionName={a.version}',f'-PcommunityVersionCode={a.version_code}','--no-daemon','--max-workers=2',':tools:camera:testReleaseUnitTest',':librealsense:assembleRelease',':tools:camera:assembleRelease')
 unsigned=next((b/'gradle/_tools_camera/outputs/apk/release').glob('*-unsigned.apk'));aar=next((b/'gradle/_librealsense/outputs/aar').glob('*.aar'))
 bt=sdk/'build-tools/35.0.0';apk=out/f'librealsense-community-L515-{a.version}-Android-unsigned.apk'
 run(bt/('zipalign.exe' if os.name=='nt' else 'zipalign'),'-f','-P','16','4',unsigned,apk)
 required=['ANDROID_KEYSTORE_BASE64','ANDROID_KEYSTORE_PASSWORD','ANDROID_KEY_ALIAS','ANDROID_KEY_PASSWORD'];available=[bool(os.environ.get(k)) for k in required]
 if any(available) and not all(available):raise RuntimeError('All four Android signing secrets must be supplied together')
 signed=all(available)
 if signed:
  key=b/'release.keystore';key.write_bytes(base64.b64decode(os.environ['ANDROID_KEYSTORE_BASE64'],validate=True))
  try:
   final=out/f'librealsense-community-L515-{a.version}-Android.apk'
   signer=bt/('apksigner.bat' if os.name=='nt' else 'apksigner')
   run(signer,'sign','--ks',key,'--ks-key-alias',os.environ['ANDROID_KEY_ALIAS'],'--ks-pass','env:ANDROID_KEYSTORE_PASSWORD','--key-pass','env:ANDROID_KEY_PASSWORD','--out',final,apk)
   run(signer,'verify','--verbose',final);apk.unlink();apk=final
  finally:key.unlink(missing_ok=True)
 run(bt/('zipalign.exe' if os.name=='nt' else 'zipalign'),'-c','-P','16','4',apk)
 for archive in [apk,aar]:run(sys.executable,ROOT/'wrappers/android/verify-native-dependencies.py',archive)
 shutil.copy2(aar,out/f'librealsense-community-L515-{a.version}-Android.aar')
 shutil.copy2(ROOT/'LICENSE',console/'LICENSE')
 shutil.copy2(ROOT/'wrappers/android/librealsense/src/main/assets/licenses/NDK-CXX-NOTICE.txt',console/'NDK-CXX-NOTICE.txt')
 collect_licenses(console/'licenses', ROOT/'third-party', b/'native')
 shutil.make_archive(str(out/f'librealsense-community-L515-{a.version}-Android-native-tools'),'zip',console)
 (out/'Android-build.json').write_text(json.dumps({'version':a.version,'version_code':a.version_code,'signed':signed,'abis':['arm64-v8a','x86_64'],'sdk1':'Windows/Linux only','native_cli':'Requires device USB permissions and suitable runtime; no desktop GUI executables on Android'},indent=2))
 if os.environ.get('GITHUB_OUTPUT'):
  with open(os.environ['GITHUB_OUTPUT'],'a') as f:f.write('signed='+str(signed).lower()+'\n'.replace('\\n','\n'))
if __name__=='__main__':main()
