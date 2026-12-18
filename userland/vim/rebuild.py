#!/usr/bin/env python3
"""Rebuild the adjacent complete Vim source bundle with the recorded SDK commands.

This file is also placed at the root of source.tar.gz as REBUILD.py. It needs
the Human68k-target SDK on PATH and performs no downloads.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk-bin', type=Path)
    parser.add_argument('--output', type=Path, default=Path('rebuilt'))
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    report = json.loads((root / 'BUILD.json').read_text())
    output = args.output.resolve()
    if output.exists():
        parser.error('output exists; choose a fresh directory')
    output.mkdir(parents=True)
    for name in ('source', 'shim'):
        shutil.copytree(root / name, output / name)
    (output / 'objects').mkdir()
    env = os.environ.copy()
    if args.sdk_bin:
        env['PATH'] = str(args.sdk_bin.resolve()) + os.pathsep + env.get('PATH', '')
    for command in report['commands']:
        subprocess.run(command, cwd=output / 'source/src' if '-c' in command else output,
                       env=env, check=True)
    actual = hashlib.sha256((output / 'VIM.X').read_bytes()).hexdigest()
    if actual != report['vim_sha256']:
        parser.error('binary differs from recorded build; check the SDK version: ' + actual)
    print('PASS complete-source rebuild:', actual)


if __name__ == '__main__':
    main()
