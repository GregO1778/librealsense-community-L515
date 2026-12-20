from pathlib import Path
import struct,zipfile,json,sys
PUBLIC_ANDROID_LIBRARIES={'libc.so','libdl.so','libm.so','liblog.so','libandroid.so','libEGL.so','libGLESv1_CM.so','libGLESv2.so','libOpenSLES.so','libz.so','libjnigraphics.so','libvulkan.so','libmediandk.so','libnativewindow.so','libaaudio.so','libneuralnetworks.so','libstdc++.so'}
def needed(data):
 if data[:6]!=b'\x7fELF\x02\x01':raise ValueError('Expected little-endian ELF64')
 offset=struct.unpack_from('<Q',data,32)[0];size,count=struct.unpack_from('<HH',data,54);segments=[];dynamic=None
 for i in range(count):
  ptype,flags,poff,va,pa,filesize,memsize,align=struct.unpack_from('<IIQQQQQQ',data,offset+i*size)
  if ptype==1:segments.append((va,poff,filesize))
  if ptype==2:dynamic=(poff,filesize)
 if dynamic is None:return []
 values={};refs=[]
 for pos in range(dynamic[0],sum(dynamic),16):
  tag,value=struct.unpack_from('<QQ',data,pos)
  if tag==0:break
  if tag==1:refs.append(value)
  else:values[tag]=value
 address=values[5];string_offset=next(poff+address-va for va,poff,filesize in segments if va<=address<va+filesize);result=[]
 for ref in refs:
  start=string_offset+ref;end=data.find(b'\0',start,string_offset+values[10]);assert end>=start;result.append(data[start:end].decode('ascii'))
 return result
def verify(path):
 with zipfile.ZipFile(path) as z:
  assert z.testzip() is None;by_abi={}
  for name in z.namelist():
   parts=name.split('/')
   if len(parts)==3 and parts[0] in ('jni','lib') and parts[-1].endswith('.so'):by_abi.setdefault(parts[1],{})[parts[-1]]=z.read(name)
  assert set(by_abi)=={'arm64-v8a','x86_64'}
  result={}
  for abi,libraries in by_abi.items():
   required={'librealsense2.so','librealsense-scan.so','libc++_shared.so'}
   missing=required-set(libraries)
   if missing:raise ValueError(f'{abi}: missing required libraries {sorted(missing)}')
   edges={}
   for name,data in libraries.items():
    dependencies=needed(data);edges[name]=dependencies
    for dependency in dependencies:
     if dependency not in libraries and dependency not in PUBLIC_ANDROID_LIBRARIES:raise ValueError(f'{abi}: {name} needs missing {dependency}')
   result[abi]=edges
  return result
if __name__=='__main__':
 result=verify(Path(sys.argv[1]));print(json.dumps(result,indent=2))
