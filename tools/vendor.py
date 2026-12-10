#!/usr/bin/env python3
"""Snapshot the installed KPC build into vendor/<build>/ and run the static analyses.

    python tools/vendor.py ["D:/games/Kiss - Psycho Circus"]

Writes vendor/<build>/ (gitignored, game files never enter git):
  bin/        copies of the engine and game binaries
  build.json  SHA-256, PE timestamp, linker and CodeView of each binary
  rez/        text data (MAPDATA, *.TXT) and the deathmatch worlds from the REZ files
  analysis/   <module>.strings.tsv, <module>.rtti.tsv, rez-<archive>.tsv
vendor/current names the newest build. <build> is kpc-<first 8 hex of object.lto's SHA-256>.
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

import rez
from pe import PE

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DEFAULT = 'D:/games/Kiss - Psycho Circus'
BINARIES = ('object.lto', 'server.dll', 'cshell.dll', 'client.exe', 'Dedicated.exe', 'psycho.exe',
            'd3d.ren', 'cres.dll', 'sres.dll', 'DE_Msg.dll')
TEXTS = ('changes.txt', 'dedicated.txt', 'readme.txt', 'help.txt', 'server.cfg', 'server_bighead.cfg',
         'autoexec.cfg', 'default.cfg', 'ChamberNotes.txt', 'KPC.reg')
ARCHIVES = ('PSYCHO.REZ', 'KPCPatch.rez')
DATA = re.compile(r'^(MAPDATA/EXTERNAL_DATA\.TXT|WORLDS/[^/]+\.TXT|MODELS/[^/]+\.TXT|WORLDS/DEATHMATCH/.*\.DAT)$', re.I)


def sha(path):
    return hashlib.sha256(open(path, 'rb').read()).hexdigest()


def main():
    game = sys.argv[1] if len(sys.argv) > 1 else DEFAULT
    build = 'kpc-' + sha(os.path.join(game, 'object.lto'))[:8]
    out = os.path.join(ROOT, 'vendor', build)
    for d in ('bin', 'rez', 'analysis', 'text'):
        os.makedirs(os.path.join(out, d), exist_ok=True)
    info = {'source': game, 'binaries': {}}
    for b in BINARIES:
        src = os.path.join(game, b)
        if not os.path.exists(src):
            continue
        shutil.copy2(src, os.path.join(out, 'bin'))
        pe = PE(os.path.join(out, 'bin', b))
        info['binaries'][b] = {'sha256': sha(src), 'size': os.path.getsize(src),
                               'timestamp': '0x%08x' % pe.timestamp, 'linker': pe.linker,
                               'codeview': pe.codeview(),
                               'exports': [n for n, _, _ in pe.exports()]}
    for t in TEXTS:
        if os.path.exists(os.path.join(game, t)):
            shutil.copy2(os.path.join(game, t), os.path.join(out, 'text'))
    if os.path.isdir(os.path.join(game, 'MapLists')):
        shutil.copytree(os.path.join(game, 'MapLists'), os.path.join(out, 'text', 'MapLists'), dirs_exist_ok=True)
    for arc in ARCHIVES:
        p = os.path.join(game, arc)
        if not os.path.exists(p):
            continue
        info.setdefault('archives', {})[arc] = {'size': os.path.getsize(p)}
        ents = list(rez.entries(p))
        with open(os.path.join(out, 'analysis', 'rez-%s.tsv' % arc.lower()), 'w', encoding='utf-8') as f:
            for name, off, n in ents:
                f.write('%s\t%d\t0x%x\n' % (name, n, off))
        # Later archives override earlier ones, as the engine's -rez order does (KPCPatch after PSYCHO).
        with open(p, 'rb') as f:
            for name, off, n in ents:
                if not DATA.search(name):
                    continue
                dst = os.path.join(out, 'rez', *name.split('/'))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                f.seek(off)
                with open(dst, 'wb') as o:
                    o.write(f.read(n))
    json.dump(info, open(os.path.join(out, 'build.json'), 'w'), indent=2)

    py = [sys.executable]
    for b in info['binaries']:
        img = os.path.join(out, 'bin', b)
        a = os.path.join(out, 'analysis', b)
        subprocess.check_call(py + [os.path.join(HERE, 'strings.py'), img, '-o', a + '.strings.tsv'])
        subprocess.check_call(py + [os.path.join(HERE, 'rtti.py'), img, '-o', a + '.rtti.tsv'])
    with open(os.path.join(ROOT, 'vendor', 'current'), 'w') as f:
        f.write(build + '\n')
    print('vendor/%s: %d binaries' % (build, len(info['binaries'])))


if __name__ == '__main__':
    main()
