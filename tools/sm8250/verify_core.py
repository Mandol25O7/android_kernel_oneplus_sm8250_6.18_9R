#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Check the embedded FDT payload and bind full builds to their Git tree."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / 'tools/sm8250'
RECEIPT = '.sm8250-core.json'


def git(*args, env=None):
    return subprocess.check_output(['git', *args], cwd=ROOT, env=env, text=True).strip()


def source_tree():
    # Keep the user's index and object store untouched, even with partial staging.
    if not (ROOT / '.git').exists():
        return 'unversioned'
    with tempfile.TemporaryDirectory() as tmp:
        index = ROOT / git('rev-parse', '--git-path', 'index')
        objects = ROOT / git('rev-parse', '--git-path', 'objects')
        env = os.environ.copy()
        env.update(GIT_INDEX_FILE=str(Path(tmp) / 'index'),
                   GIT_OBJECT_DIRECTORY=tmp,
                   GIT_ALTERNATE_OBJECT_DIRECTORIES=str(objects),
                   GIT_OPTIONAL_LOCKS='0')
        if index.exists():
            shutil.copyfile(index, env['GIT_INDEX_FILE'])
        git('add', '-A', '--', '.', env=env)
        return git('write-tree', env=env)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def verify(out, target=None):
    arch = out / 'arch/arm64'
    profiles = json.loads((TOOLS / 'target_profiles.json').read_text())['targets']
    boards = [profiles[target]] if target else list(profiles.values())
    active = [board for board in boards if board['dts_ready']]
    names = [board['dtb_name'] for board in active]
    if len(names) < (1 if target else 2) or len(set(names)) != len(names):
        raise ValueError('empty, incomplete or duplicate DTB list')
    paths = [arch / 'boot/dts' / name for name in names]
    table = (arch / 'kernel/sm8250-dtb-table.inc').read_bytes()
    with tempfile.TemporaryDirectory() as tmp:
        regenerated = Path(tmp) / 'table'
        subprocess.run([sys.executable, '-B', TOOLS / 'gen_fdt_table.py',
                        '--out', regenerated, *paths], check=True, stdout=subprocess.PIPE)
        if table != regenerated.read_bytes():
            raise ValueError('generated table differs from registered DTBs')
    blob = bytearray()
    hashes = {}
    for board, path in zip(active, paths):
        data = path.read_bytes()
        entry = (f".project_id = {board['project_id']}U, .offset = {len(blob)}U, "
                 f".size = {len(data)}U")
        if entry.encode() not in table:
            raise ValueError(f'project ID mismatch for {path.name}')
        blob.extend(data)
        blob.extend(bytes(-len(blob) % 8))
        hashes[board['dtb_name']] = digest(data)
    image = (arch / 'boot/Image').read_bytes()
    if image[56:60] != b'ARM\x64' or blob not in image:
        raise ValueError('invalid arm64 Image or missing embedded DTB payload')
    return dict(Image=digest(image), dtbs=hashes, table=digest(table),
                config=digest((out / '.config').read_bytes()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--begin', action='store_true')
    group.add_argument('--finish', metavar='TREE')
    group.add_argument('--single', metavar='TARGET')
    args = parser.parse_args()
    receipt = args.out / RECEIPT
    if args.begin:
        receipt.unlink(missing_ok=True)
        print(source_tree())
        return
    result = verify(args.out, args.single)
    if args.finish:
        if source_tree() != args.finish:
            raise ValueError('source changed during core build, rebuild before committing')
        result['tree'] = args.finish
        with tempfile.NamedTemporaryFile('w', dir=args.out, delete=False) as tmp:
            json.dump(result, tmp, sort_keys=True)
        os.replace(tmp.name, receipt)
    print(json.dumps(result, sort_keys=True))


if __name__ == '__main__':
    try:
        main()
    except (KeyError, OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f'core verification failed: {error}')
