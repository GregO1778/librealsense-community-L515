"""Exercise the native GPSD receiver on loopback, with synthetic fixes only."""
import json, pathlib, socket, subprocess, sys, threading
helper=pathlib.Path(sys.argv[1]);output=pathlib.Path(sys.argv[2]);done=threading.Event();errors=[]
with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as server:
 server.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);server.bind(('127.0.0.1',2947));server.listen(1);server.settimeout(10)
 def serve():
  try:
   conn,_=server.accept()
   with conn:
    conn.settimeout(5);watch=conn.recv(4096)
    if b'WATCH' not in watch:raise RuntimeError('Receiver did not request GPSD watch mode')
    samples=[{'class':'TPV','mode':1},{'class':'TPV','mode':3,'lat':5.25,'lon':-10.5,'altHAE':12.0,'altMSL':8.0,'epx':0.2,'epy':0.3,'epv':0.5}]
    conn.sendall(('\n'.join(json.dumps(x) for x in samples)+'\n').encode());done.wait(10)
  except Exception as error:errors.append(error)
 worker=threading.Thread(target=serve,daemon=True);worker.start()
 try:subprocess.run([str(helper),str(output),'gpsd'],check=True,timeout=20)
 finally:done.set();worker.join(3)
 if errors:raise errors[0]
 if worker.is_alive():raise RuntimeError('Synthetic GPSD fixture did not shut down')
records=[json.loads(line) for line in (output/'gnss.jsonl').read_text().splitlines()]
valid=[r for r in records if r.get('source')=='gpsd' and r.get('valid') is True]
invalid=[r for r in records if r.get('source')=='gpsd' and r.get('valid') is False]
assert valid and invalid,'Missing valid/invalid GPSD export records'
assert valid[0]['latitude_deg']==5.25 and valid[0]['longitude_deg']==-10.5
assert valid[0]['altitude_ellipsoid_m']==12.0 and valid[0]['altitude_msl_m']==8.0
assert 'latitude_deg' not in invalid[0],'Invalid receiver fix invented coordinates'
manifest=json.loads((output/'manifest.json').read_text());assert manifest['geometry']['world_transform_applied'] is False
print('Synthetic GNSS receiver integration passed: validity, coordinates, both altitude references, local geometry retained')
