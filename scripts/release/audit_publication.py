#!/usr/bin/env python3
"""Check the tracked publication tree; report filenames, never matched secrets."""
import argparse, hashlib, pathlib, re, subprocess, sys
DENIED_PARTS = {"work", "outputs", "node_modules", ".gradle", ".cxx", "__pycache__", ".community-ccache"}
DENIED_SUFFIXES = {".keystore", ".jks", ".pfx", ".p12", ".apk", ".aar", ".idsig", ".ply", ".pcd", ".bag", ".raw", ".jsonl", ".nmea", ".ubx", ".rtcm", ".db", ".db3", ".sqlite", ".sqlite3"}
SECRETS = [re.compile(rb"sk-(?:proj-|svcacct-)[A-Za-z0-9_-]{24,}"), re.compile(rb"gh[pousr]_[A-Za-z0-9]{30,}"), re.compile(rb"github_pat_[A-Za-z0-9_]{40,}"),
           re.compile(rb"-----BEGIN (?:RSA |EC |OPENSSH |DSA |ENCRYPTED )?PRIVATE KEY-----"), re.compile(rb"AKIA[0-9A-Z]{16}")]
LOCAL_PATHS = [re.compile(rb"[CG]:[\\/]Users[\\/]grego", re.I), re.compile(rb"G:[\\/]ChatGPT[\\/]Codex", re.I)]
PUBLIC_FIXTURES = {'unit-tests/resources/single_depth_color_640x480.bag': 'f52333d593babdd569425d032b8083b733cdc1c4bd0999c9b7f852fd6971f247'}
def issues(name, data):
 if name in PUBLIC_FIXTURES and hashlib.sha256(data).hexdigest()==PUBLIC_FIXTURES[name]:return []
 p=pathlib.PurePosixPath(name)
 result=[]
 if len(p.parts)==1 and p.name.lower()=="version":result.append("shadows the C++ standard version header on Windows")
 if DENIED_PARTS.intersection(p.parts) or p.suffix.lower() in DENIED_SUFFIXES or p.name in {'.env','local.properties','adbkey','adbkey.pub'}:
  result.append('private/generated filename')
 if len(data)>95*1024*1024: result.append('exceeds GitHub source size policy')
 if any(pattern.search(data) for pattern in SECRETS):result.append('credential/private-key pattern')
 if b'\0' not in data and any(pattern.search(data) for pattern in LOCAL_PATHS):result.append('machine-specific private path')
 return result
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--root',type=pathlib.Path,default=pathlib.Path(__file__).resolve().parents[2]);args=ap.parse_args()
 root=args.root.resolve();names=subprocess.check_output(['git','-C',str(root),'ls-files','-z']).decode().split('\0');count=0;failed=[]
 for name in filter(None,names):
  p=root/name
  if not p.is_file():continue
  count+=1
  for issue in issues(name,p.read_bytes()):failed.append(f'{name}: {issue}')
 for issue in failed:print(issue,file=sys.stderr)
 print(f'Publication audit: {count} tracked files, {len(failed)} findings')
 return bool(failed)
if __name__=='__main__':sys.exit(main())
