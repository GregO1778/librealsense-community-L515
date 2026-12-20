import os, pathlib, shutil

def collect_licenses(destination, *roots):
    destination = pathlib.Path(destination)
    for index, root in enumerate(roots):
        root = pathlib.Path(root)
        for current, directories, files in os.walk(root):
            directories[:] = [d for d in directories if d not in {'.git', 'stage', 'package', 'fixtures', 'node_modules', 'cargo-target', 'react-backend', '__pycache__'}]
            for name in files:
                upper = name.upper()
                if 'LICENSE' in upper or upper.startswith('COPYING') or upper.startswith('NOTICE'):
                    source = pathlib.Path(current) / name
                    if source.is_file() and source.stat().st_size < 5 * 1024 * 1024:
                        target = destination / str(index) / source.relative_to(root)
                        target.parent.mkdir(parents=True, exist_ok=True)
                        shutil.copy2(source, target)
