#!/usr/bin/env python3
"""Build the restored SDK and offline scan tests; package community installers."""
import argparse, json, os, pathlib, shutil, subprocess, sys, urllib.request, zipfile
from licenses import collect_licenses
ROOT=pathlib.Path(__file__).resolve().parents[2]
def run(*args,**kwargs):
 print('+',' '.join(map(str,args)),flush=True);subprocess.run(list(map(str,args)),check=True,**kwargs)
def executable(build,name):
 suffix='.exe' if os.name=='nt' else ''
 for p in [build/'Release'/(name+suffix),build/(name+suffix)]:
  if p.is_file():return p
 raise FileNotFoundError(name)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--build-dir',type=pathlib.Path,required=True);ap.add_argument('--output-dir',type=pathlib.Path,required=True);ap.add_argument('--version',default='2.59.2-scan.1.5');ap.add_argument('--jobs',default='2');ap.add_argument('--inno');a=ap.parse_args()
 build=a.build_dir.resolve();out=a.output_dir.resolve();out.mkdir(parents=True,exist_ok=True)
 stage=build/'stage';prefix=stage if os.name=='nt' else stage/'usr';generator=['-G','Visual Studio 17 2022','-A','x64'] if os.name=='nt' else ['-G','Ninja']
 if os.name!='nt' and shutil.which('ccache'):generator+=['-DCMAKE_C_COMPILER_LAUNCHER=ccache','-DCMAKE_CXX_COMPILER_LAUNCHER=ccache']
 flags=['-DCMAKE_BUILD_TYPE=Release','-DBUILD_SHARED_LIBS=ON','-DBUILD_WITH_STATIC_CRT=ON','-DBUILD_TOOLS=ON','-DBUILD_EXAMPLES=ON','-DBUILD_GRAPHICAL_EXAMPLES=ON','-DBUILD_GLSL_EXTENSIONS=ON','-DBUILD_WITH_DDS=ON','-DBUILD_WITH_TM2=ON','-DBUILD_LEGACY_SDK1=ON','-DBUILD_UNIT_TESTS=OFF','-DBUILD_PYTHON_BINDINGS=ON','-DCMAKE_INSTALL_LIBDIR=lib','-DBUILD_WITH_CPU_EXTENSIONS=OFF','-DCHECK_FOR_UPDATES=ON','-DENABLE_AI_ASSISTANT=ON','-DENABLE_STATS=OFF',f'-DPython_EXECUTABLE={sys.executable}',f'-DPYTHON_EXECUTABLE={sys.executable}']
 install_prefix=str(prefix) if os.name=='nt' else '/usr'
 flags += [f'-DCMAKE_INSTALL_PREFIX={install_prefix}',f'-DPYTHON_INSTALL_DIR={install_prefix}/python']
 if os.name!='nt':flags+=['-DFORCE_RSUSB_BACKEND=ON']
 run('cmake','-S',ROOT,'-B',build,*generator,*flags)
 run('cmake','--build',build,'--config','Release','--parallel',a.jobs)
 install_env=os.environ.copy()
 if os.name!='nt':install_env['DESTDIR']=str(stage)
 run('cmake','--install',build,'--config','Release','--prefix',install_prefix,env=install_env)
 run('ctest','--test-dir',build/'legacy/sdk1','-C','Release','--output-on-failure')
 scan=build/'scan-offline';sdk=prefix/'lib'/('realsense2.lib' if os.name=='nt' else 'librealsense2.so')
 run('cmake','-S',ROOT/'tools/scan-export/standalone','-B',scan,*generator,'-DCMAKE_BUILD_TYPE=Release',f'-DSCAN_SDK_LIBRARY={sdk}',f'-DSCAN_JSON_INCLUDE={build}/third-party/json/include')
 run('cmake','--build',scan,'--config','Release','--parallel',a.jobs)
 env=os.environ.copy();env['PATH']=str(prefix/'bin')+os.pathsep+env.get('PATH','');env['LD_LIBRARY_PATH']=str(prefix/'lib')+os.pathsep+env.get('LD_LIBRARY_PATH','')
 tests=[('scan-export-tests','raw-export'),('scan-reconstruction-core-tests',None),('scan-reconstruction-tests','tracking-session'),('scan-loop-tests',None),('scan-loop-file-tests','loop-files'),('scan-atlascan-tests','atlascan')]
 fixtures=build/'fixtures';fixtures.mkdir(exist_ok=True)
 for name,fixture in tests:
  args=[executable(scan,name)]
  if fixture:args+=[fixtures/fixture]
  run(*args,env=env)
 receiver=executable(scan,'scan-receiver-tests')
 if os.name=='nt':run(receiver,fixtures/'receiver-disabled','none',env=env)
 else:run(sys.executable,ROOT/'scripts/release/test_receiver_fixture.py',receiver,fixtures/'receiver-gpsd',env=env)
 for name in ['rs-scan-export','rs-scan-loop-close','rs-scan-atlascan-export']:shutil.copy2(executable(scan,name),prefix/'bin')
 required=['realsense-viewer','rs-depth-quality','rs-fw-update','rs-dds-adapter','rs-dds-config','rs-enumerate-devices','rs-terminal','rs-sdk1-bridge','rs-scan-export','rs-scan-loop-close','rs-scan-atlascan-export']
 for name in required:
  if not (prefix/'bin'/(name+('.exe' if os.name=='nt' else ''))).is_file():raise FileNotFoundError('Missing required release tool: '+name)
 # Preserve license material with the SDK package and record source identity.
 docs=stage if os.name=='nt' else prefix/'share/doc/librealsense-community'
 docs.mkdir(parents=True,exist_ok=True)
 shutil.copy2(ROOT/'LICENSE',docs/'LICENSE')
 if (ROOT/'NOTICE').exists():shutil.copy2(ROOT/'NOTICE',docs/'NOTICE')
 shutil.copytree(ROOT/'doc',prefix/'share/doc/librealsense-community',dirs_exist_ok=True)
 collect_licenses(prefix/'share/librealsense-community/licenses', ROOT/'third-party', build/'third-party')
 (docs/'COMMUNITY-BUILD.json').write_text(json.dumps({'version':a.version,'commit':subprocess.check_output(['git','-C',str(ROOT),'rev-parse','HEAD'],text=True).strip(),'platform':sys.platform,'hardware_tests':'Not run on hosted runners; see documented physical validation scope'},indent=2))
 if os.name=='nt':
  for source,dest in [('realsense-viewer.exe','RealSense.Viewer.exe'),('rs-depth-quality.exe','Depth.Quality.Tool.exe'),('rs-fw-update.exe','RealSense.FW.Update.exe')]:shutil.copy2(prefix/'bin'/source,prefix/'bin'/dest)
  run('cmake',f'-DSTAGE={stage}',f'-DBUILD={build}','-P',ROOT/'scripts/release/windows-runtime.cmake')
  redist=stage/'redist';redist.mkdir(exist_ok=True);urllib.request.urlretrieve('https://aka.ms/vs/17/release/vc_redist.x64.exe',redist/'VC_redist.x64.exe')
  run(a.inno or 'iscc',f'/DStageDir={stage}',f'/DReleaseVersion={a.version}',f'/DOutputDir={out}',ROOT/'scripts/release/windows.iss')
  shutil.make_archive(str(out/f'librealsense-community-L515-{a.version}-Windows-x64'),'zip',stage)
 else:
  launcher=prefix/'bin/realsense-community-viewer'
  launcher.write_text('#!/bin/sh\nprefix=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)\nexport LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"\nexec "$prefix/bin/realsense-viewer" "$@"\n')
  launcher.chmod(0o755)
  applications=prefix/'share/applications';applications.mkdir(parents=True,exist_ok=True)
  (applications/'librealsense-community.desktop').write_text('[Desktop Entry]\nType=Application\nName=Librealsense Community Viewer\nExec=realsense-community-viewer\nTerminal=false\nCategories=Development;Graphics;\n')
  rules=stage/'lib/udev/rules.d';rules.mkdir(parents=True,exist_ok=True);shutil.copy2(ROOT/'config/99-realsense-libusb.rules',rules)
  package=build/'package';run('cmake','-S',ROOT/'scripts/release/package','-B',package,f'-DSTAGE={stage}',f'-DRELEASE_VERSION={a.version}')
  package_output=build/'packages'
  for generator_name in ['DEB','TGZ']:run('cpack','--config',package/'CPackConfig.cmake','-G',generator_name,'-B',package_output)
  for pattern in ['*.deb','*.tar.gz']:
   for artifact in package_output.glob(pattern):shutil.copy2(artifact,out/artifact.name)
 print('Desktop SDK and installers complete:',out)
if __name__=='__main__':main()
