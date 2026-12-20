#!/usr/bin/env python3
"""Freeze the REST backend against this build's bindings and bundle React Viewer."""
import argparse, json, os, pathlib, shutil, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[2]
def run(*args,**kw):
 print('+',' '.join(map(str,args)),flush=True);subprocess.run(list(map(str,args)),check=True,**kw)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--build-dir',type=pathlib.Path,required=True);ap.add_argument('--output-dir',type=pathlib.Path,required=True);ap.add_argument('--version',required=True);a=ap.parse_args()
 b=a.build_dir.resolve();out=a.output_dir.resolve();prefix=b/'stage' if os.name=='nt' else b/'stage/usr'
 api=ROOT/'wrappers/rest-api';viewer=api/'tools/react-viewer';env=os.environ.copy()
 env['PYTHONPATH']=str(prefix/'python')+os.pathsep+str(prefix/'bin')+os.pathsep+str(api);env['PATH']=str(prefix/'bin')+os.pathsep+env.get('PATH','');env['LD_LIBRARY_PATH']=str(prefix/'lib')+os.pathsep+env.get('LD_LIBRARY_PATH','');env['APPIMAGE_EXTRACT_AND_RUN']='1'
 run(sys.executable,'-m','pip','install','-r',api/'requirements.txt','pyinstaller==6.16.0')
 # Validate the restored bindings, never substitute the PyPI SDK.
 probe="import os; "
 if os.name=='nt':probe+=f"dlls=os.add_dll_directory({str(prefix/'bin')!r}); "
 probe+='import pyrealsense2; print(pyrealsense2.__file__)'
 run(sys.executable,'-c',probe,env=env)
 backend=b/'react-backend';args=[sys.executable,'-m','PyInstaller','--noconfirm','--onedir','--name','realsense_api','--distpath',backend/'dist','--workpath',backend/'work','--specpath',backend,'--paths',prefix/'python','--paths',prefix/'bin','--paths',api]
 for module in ['app','uvicorn','engineio','socketio','aiortc','av','pyrealsense2']:args+=['--collect-submodules',module]
 for module in ['aiortc','av','numpy']:args+=['--collect-data',module]
 separator=';' if os.name=='nt' else ':'
 for library in (prefix/('bin' if os.name=='nt' else 'lib')).glob('*.dll' if os.name=='nt' else '*.so*'):
  if library.is_file():args+=['--add-binary',str(library)+separator+'.']
 args+=[api/'main.py'];run(*args,env=env)
 resources=viewer/'src-tauri/resources/realsense_api';shutil.copytree(backend/'dist/realsense_api',resources,dirs_exist_ok=True)
 run(resources/('realsense_api.exe' if os.name=='nt' else 'realsense_api'),'--help',env=env)
 npm='npm.cmd' if os.name=='nt' else 'npm'
 run(npm,'ci',cwd=viewer,env=env)
 cfg=b/'tauri-community.json';cfg.write_text(json.dumps({'package':{'productName':'Librealsense Community React Viewer','version':a.version},'tauri':{'bundle':{'identifier':'org.librealsense.community.viewer'}}}))
 env['CARGO_TARGET_DIR']=str(b/'cargo-target')
 run(npm,'run','tauri:build','--','--config',cfg,'--bundles','nsis' if os.name=='nt' else 'deb',cwd=viewer,env=env)
 bundles=list((b/'cargo-target/release/bundle').rglob('*.exe' if os.name=='nt' else '*.deb'))
 if not bundles:raise RuntimeError('No React Viewer installer was produced')
 for index,bundle in enumerate(bundles):
  suffix='Windows-x64-setup.exe' if os.name=='nt' else 'Linux-x64.deb'
  shutil.copy2(bundle,out/f'librealsense-community-L515-{a.version}-React-{index}-{suffix}')
if __name__=='__main__':main()
