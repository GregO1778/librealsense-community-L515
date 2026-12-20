import argparse, hashlib, pathlib
ap=argparse.ArgumentParser();ap.add_argument('directory',type=pathlib.Path);a=ap.parse_args()
files=sorted(p for p in a.directory.iterdir() if p.is_file() and p.name!='SHA256SUMS.txt')
(a.directory/'SHA256SUMS.txt').write_text(''.join(hashlib.file_digest(p.open('rb'),'sha256').hexdigest()+'  '+p.name+'\n' for p in files))
print('Checksummed',len(files),'artifacts')
