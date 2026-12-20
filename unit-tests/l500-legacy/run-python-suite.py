#!/usr/bin/env python3
# License: Apache 2.0. See LICENSE file in root directory.
# Copyright(c) 2026 RealSense, Inc. All Rights Reserved.
"""Run restored L500 Python tests in separate processes with an L500-only context."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--list', action='store_true', help='List tests without loading the SDK')
    parser.add_argument('--regex', default='.*')
    parser.add_argument('--sdk-dir', type=Path, help='Directory containing the patched Python extension and SDK DLL')
    parser.add_argument('--fw-data', type=Path, help='Historical firmware fixtures used by compatibility tests')
    parser.add_argument('--allow-firmware-update', action='store_true', help='Explicitly permit the firmware-update test to write firmware')
    args = parser.parse_args()
    suite = Path(__file__).resolve().parent
    selected = [p for p in sorted(suite.rglob('test-*.py')) if re.search(args.regex, p.relative_to(suite).as_posix())]
    if args.list:
        for path in selected:
            print(path.relative_to(suite).as_posix())
        return 0
    env = os.environ.copy()
    paths = [suite, suite.parent / 'py', suite / 'live/frames']
    if args.sdk_dir:
        paths.insert(0, args.sdk_dir.resolve())
        env['WIN_BUILD_DIR'] = str(args.sdk_dir.resolve())
        env['PATH'] = str(args.sdk_dir.resolve()) + os.pathsep + env.get('PATH', '')
    env['PYTHONPATH'] = os.pathsep.join(map(str, paths)) + os.pathsep + env.get('PYTHONPATH', '')
    env.pop('L500_LEGACY_ALLOW_FIRMWARE_UPDATE', None)
    if args.allow_firmware_update:
        env['L500_LEGACY_ALLOW_FIRMWARE_UPDATE'] = '1'
    if args.fw_data:
        env['L500_LEGACY_FW_DATA'] = str(args.fw_data.resolve())
    probe = subprocess.run([sys.executable, '-c', 'import pyrealsense2 as rs; import sys; sys.exit(0 if len(rs.context(\'{"inherit":false,"dds":false,"device-mask":8}\').query_devices()) else 77)'], env=env)
    if probe.returncode == 77:
        print('SKIP: no L500 device connected')
        return 77
    if probe.returncode:
        return probe.returncode
    failed = []
    for path in selected:
        source = path.read_text()
        name = path.relative_to(suite).as_posix()
        reason = None
        if re.search(r'#\s*test:donotrun', source):
            reason = 'historically disabled'
        elif '#test:flag windows' in source and sys.platform != 'win32':
            reason = 'Windows-only'
        elif path.name == 'test-fw-update.py' and not args.allow_firmware_update:
            reason = 'firmware writes require explicit opt-in'
        elif path.name == 'test-device-fw-compatibility.py' and not args.fw_data:
            reason = 'requires historical firmware fixtures (--fw-data)'
        if reason:
            print('SKIP:', name, '-', reason, flush=True)
            continue
        timeout = re.search(r'#\s*test:timeout\s+(\d+)', source)
        print('RUN:', name, flush=True)
        try:
            result = subprocess.run([sys.executable, str(path)], cwd=suite, env=env, timeout=int(timeout.group(1)) if timeout else 600)
            if result.returncode:
                failed.append(name)
        except subprocess.TimeoutExpired:
            failed.append(name + ' (timeout)')
    for name in failed:
        print('FAIL:', name)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
