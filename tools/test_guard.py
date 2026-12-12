import json
import sys
from pathlib import Path
from guard import check, load_release_guard

release = load_release_guard(Path(sys.argv[1]))
for name, data in [('bad.rpx', b'synthetic'), ('bad.bti', b'synthetic'),
                   ('archive.bin', b'Yaz' + b'0' + b'synthetic'),
                   ('source.cpp', b'WWHD_' + b'FUNC(0x12345678)'),
                   ('source.cpp', b'gabi::' + b'call<'),
                   ('notes.txt', b'NOT FOR ' + b'PUBLICATION'),
                   ('key.txt', b'1' * 32), ('build/gen/table.c', b'synthetic')]:
    assert check(name, data, release), name
assert not check('mod.c', b'/* authored guest code */', release)
assert not check('assets/original.png', b'\x89PNG\r\n\x1a\nsynthetic original art', release)
assert check('assets/game.bti', b'synthetic', release)
assert check('textures/renamed.png', b'Yaz' + b'0' + b'synthetic', release)
print('Synthetic forbidden extension/magic/key/recompiler/non-public guard checks passed')

from guard import setup_policy
for name,data in [('hidden/.secret.py',b'# secret'),('object.dat',b'\x7fELFsynthetic'),('archive.txt',b'PK\x03\x04synthetic'),('mod.elf',b'text'),('mod.c',b'x'* (2*1024*1024+1)),('encoded.py',b"payload='"+b'A'*1100+b"'")]:
    assert check(name,data,release,source=True),name
assert not check('mod.c',b'/* readable guest source */',release,source=True)
assert not setup_policy('setup.py','import struct, zlib, math, json\nimport safe_io\ncontext=safe_io.arguments()\ndata=context.read_game(0,32)\ncontext.write_data("map.png",data)\n')
for source in ('import subprocess','from urllib.request import urlopen','import pathlib as p','eval("1")','getattr(object,"write")','x.__class__','open("outside","w")','x.write_bytes(b"x")','import importlib','from . import hidden'):
    assert setup_policy('setup.py',source),source
assert setup_policy('safe_io.py','import subprocess',helper=True)
assert setup_policy('safe_io.py','import os\nos.system("bad")',helper=True)
print('Source-only and setup AST checks passed; review still required')

assert check('bytes.c',b'const char data[]={'+b'0x12,'*130+b'};',release,source=True)
assert check('nested/.hidden.py',b'pass',release,source=True)
assert check('.github/.hidden',b'pass',release,source=True)
assert check('control.py',b'pass'+bytes([1]),release,source=True)

# These strings are parsed only; none of their effects are ever executed.
for source in ('from safe_io import os', 'import safe_io\nsafe_io.os',
               'import safe_io as capability\ncapability.os',
               'import safe_io as capability\nother=capability',
               'import safe_io\nsafe_io.arguments(["--data","elsewhere"])',
               'from safe_io import arguments as context',
               'from prepare import safe_io as capability',
               'from json import __builtins__ as hidden',
               'context._data', 'context._source'):
    assert setup_policy('setup.py',source,local_modules=['prepare']),source
assert not setup_policy('setup.py','import safe_io as capability\ncontext=capability.arguments()\ncontext.write_data("map.png",b"data")')

# Exercise the same trusted-base diff function used by PR CI against a real repo.
import subprocess
import tempfile
from guard import protected_pr_changes
with tempfile.TemporaryDirectory(prefix='trusted-policy-') as temporary:
    root=Path(temporary)
    def git(*args):
        return subprocess.check_output(['git','-C',str(root),*args],text=True).strip()
    git('init','-q')
    git('config','user.name','Synthetic policy test')
    git('config','user.email','policy@example.invalid')
    for name in ['tools/package.py','tools/validate.py','tools/test_package.py','gc-minimap/tests/test_formats.py','gc-minimap/tools/safe_io.py','index.json','sdk.json','.github/workflows/packages.yml','.github/CODEOWNERS','gc-minimap/mod.c']:
        path=root/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('authored synthetic baseline\n')
    git('add','.');git('commit','-qm','authored baseline');base=git('rev-parse','HEAD')
    for path in root.rglob('*'):
        if path.is_file() and '.git' not in path.parts:path.write_text('authored synthetic change\n')
    git('add','.');git('commit','-qm','authored changes')
    problems=protected_pr_changes(root,base)
    for name in ['tools/package.py','tools/validate.py','tools/test_package.py','gc-minimap/tests/test_formats.py','gc-minimap/tools/safe_io.py','index.json','sdk.json','.github/workflows/packages.yml','.github/CODEOWNERS']:
        assert any(problem.startswith(name+':') for problem in problems),name
    assert not any(problem.startswith('gc-minimap/mod.c:') for problem in problems)
print('Trusted-base policy protects all CI entrypoints and setup capability context')

for source in ('import bz2\nbz2.BZ2File(\"outside\",\"w\")','from lzma import LZMAFile','from bz2 import io','import compression\ncompression.zstd.open(\"outside\",\"w\")'):
    assert setup_policy('codec.py',source),source

assert check('renamed.png',b'RVZ'+bytes([1])+b'authored',release)
assert check('renamed.png',b'WIA'+bytes([1])+b'authored',release)

# Licensed original artwork: flat <mod>/assets/*.png|*.glb with matching content, listed in assets/ASSETS.md.
from guard import licensed_asset, scan
assert licensed_asset('notebook/assets/icon.png') and licensed_asset('notebook/assets/notebook_game.glb')
for name in ('notebook/assets/sub/icon.png','notebook/icon.png','notebook/assets/icon.jpg','notebook/assets/Icon.PNG','notebook/assets/.icon.png'):
    assert not licensed_asset(name),name
assert not check('notebook/assets/icon.png',b'\x89PNG\r\n\x1a\nauthored',release,source=True)
assert not check('notebook/assets/model.glb',b'glTF\x02\x00\x00\x00authored',release,source=True)
assert check('notebook/assets/model.glb',b'\x89PNG\r\n\x1a\nwrong type',release,source=True)
assert check('notebook/assets/icon.png',b'Yaz'+b'0'+b'renamed game archive',release,source=True)
assert not check('notebook/assets/icon.png',b'\x89PNG\r\n\x1a\n'+b'x'*(4*1024*1024),release,source=True)  # 8 MiB per file
assert check('notebook/assets/icon.png',b'\x89PNG\r\n\x1a\n'+b'x'*(8*1024*1024),release,source=True)
assert check('notebook/icon.png',b'\x89PNG\r\n\x1a\nauthored',release,source=True)
with tempfile.TemporaryDirectory(prefix='licensed-assets-') as temporary:
    root=Path(temporary)
    def git(*args): return subprocess.check_output(['git','-C',str(root),*args],text=True).strip()
    git('init','-q')
    mod=root/'notebook';(mod/'assets').mkdir(parents=True)
    (mod/'manifest.json').write_text('{"id":"notebook","kind":"guest"}');(mod/'README.md').write_text('authored');(mod/'LICENSE').write_text('authored')
    (mod/'assets'/'icon.png').write_bytes(b'\x89PNG\r\n\x1a\nauthored')
    (mod/'assets'/'model.glb').write_bytes(b'glTF\x02\x00\x00\x00authored')
    def problems(): return [p for p in scan(root,Path(sys.argv[1])) if 'assets' in p]
    assert any('ASSETS.md' in p and 'missing' in p for p in problems())
    (mod/'assets'/'ASSETS.md').write_text('icon.png: by the author, drawn by hand.\n')
    found=problems()
    assert any('licence' in p for p in found) and any('model.glb: not listed' in p for p in found),found
    (mod/'assets'/'ASSETS.md').write_text('icon.png and model.glb: by the author. Licence: as LICENSE.\n')
    assert not problems(),problems()
print('Licensed asset checks passed: location, type, size, game magic and provenance listing')

# Music assets: flat .rmc (rime codec) in assets/, decoding fully, stated original and listed; .bin and other embedded data refused.
import struct
from guard import MAX_STAGE_MOD_ASSETS
import rmc
STEP=[i*99 for i in range(41)]+[4096]          # authored synthetic tables: every symbol possible
COEF=[i*256 for i in range(16)]+[4096]
def rans(symbols):
    """byte-wise rANS (the encoder side of rmc.h's decoder) for (start, freq) pairs of a 4096 total"""
    x,out=1<<23,bytearray()
    for start,freq in reversed(symbols):
        while x>=freq<<19: out.append(x&255);x>>=8
        x=(x//freq<<12)+x%freq+start
    return x.to_bytes(4,'big')+bytes(reversed(out))
def silent_frame():
    flat=[(0,2048)]*4                                  # long window, no slopes, left/right
    step=[(STEP[20],STEP[21]-STEP[20])]*25             # every band's step unchanged
    zero=[(0,256)]*968                                  # every coefficient zero
    return flat+(step+zero)*2
def silent_rmc(names=('theme',),frames=2,loop=0,extra=b''):
    tracks=[]
    for _ in names:
        assert 2<=frames<=9                                # frames 0..frames-2 form one chunk, the last frame its own
        first=rans(sum((silent_frame() for _ in range(frames-1)),[]))
        tracks.append((first,rans(silent_frame())))
    head=b'RMC1'+struct.pack('<HHII',1,len(names),32000,sum(len(a)+len(b) for a,b in tracks)+len(extra))
    head+=struct.pack('<84H',*(STEP+STEP))+struct.pack('<765H',*(COEF*45))+b'\0\0'
    at=0
    for name,(a,b) in zip(names,tracks):
        head+=name.encode().ljust(28,b'\0')+struct.pack('<5I',at,len(a)+len(b),frames,len(a),loop);at+=len(a)+len(b)
    return head+b''.join(a+b for a,b in tracks)+extra
good=silent_rmc(('theme','hold'),frames=5,loop=1)
assert rmc.check(good)==[],rmc.check(good)
assert rmc.check(silent_rmc(extra=b'xx'))                                    # trailing data
assert rmc.check(good[:-1])                                                  # truncated
assert rmc.check(b'RMC1'+good[4:6]+b'\0\0'+good[8:])                        # no tracks
assert licensed_asset('island/assets/isle_day.rmc') and not licensed_asset('island/assets/isle_day.ogg')
assert not check('island/assets/isle_day.rmc',good,release,source=True)
assert check('island/assets/isle_day.rmc',b'RIFF....WAVE',release,source=True)            # not .rmc
assert check('island/assets/isle_day.rmc',good+b'x',release,source=True)                  # trailing byte
assert check('island/assets/isle_day.rmc',good+b'x'*(8*1024*1024),release,source=True)   # over 8 MiB
assert check('island/sky_music.bin',b'synthetic',release,source=True)                     # .bin refused
assert check('island/src/music.c',b'__asm__(".incbin \\"sky_music.bin\\"\\n");',release,source=True)    # embedded blob
assert check('island/src/music.c',b'__asm__(".incbin \\"../assets/sky.png\\"\\n");',release,source=True) # no embedding
assert check('island/src/music.c',b'#em'+b'bed "../../other/assets/sky.rmc"',release,source=True)
assert any('wwhd_asset_read' in p for p in check('island/src/music.c',b'__asm__(".incbin \\"../assets/sky.rmc\\"\\n");',release,source=True))   # not even its own .rmc: streamed instead
assert not check('island/src/music.c',b's32 n = wwhd_asset_read("assets/sky.rmc", 0, win, 4096);\n',release,source=True)
with tempfile.TemporaryDirectory(prefix='music-assets-') as temporary:
    root=Path(temporary)
    subprocess.check_output(['git','-C',str(root),'init','-q'])
    def mod(name,stages,files):
        folder=root/name;(folder/'assets').mkdir(parents=True);(folder/'src').mkdir()
        manifest={'id':name,'kind':'guest'}
        if stages: manifest['stages']=[{'id':'isle'}]
        (folder/'manifest.json').write_text(json.dumps(manifest));(folder/'README.md').write_text('a');(folder/'LICENSE').write_text('a')
        for file,size in files: (folder/'assets'/file).write_bytes(b'\x89PNG\r\n\x1a\n'+b'x'*size)
        return folder
    big=7*1024*1024
    small=mod('small',False,[('a.png',big),('b.png',big),('c.png',big)])          # 21 MiB, no stages: over 16
    island=mod('island',True,[('a.png',big),('b.png',big),('c.png',big)])         # 21 MiB with stages: within 96
    (island/'assets'/'theme.rmc').write_bytes(good)
    (island/'src'/'mod.c').write_text('__asm__(".incbin \\"../assets/theme.rmc\\"\\n.incbin \\"../assets/gone.rmc\\"\\n");\n')
    listing='| a.png, b.png, c.png | by the author | Licence: CC BY 4.0 |\n'
    (small/'assets'/'ASSETS.md').write_text(listing);(island/'assets'/'ASSETS.md').write_text(listing+'| theme.rmc | music by the author | CC BY 4.0 |\n')
    found=[p for p in scan(root,Path(sys.argv[1])) if 'assets' in p]
    assert any(p.startswith('small: licensed assets exceed 16 MiB') for p in found),found
    assert not any(p.startswith('island: licensed assets exceed') for p in found),found
    assert any('theme.rmc: its line in assets/ASSETS.md must say it is original, not game audio' in p for p in found),found
    embeds=[p for p in scan(root,Path(sys.argv[1])) if 'embeds' in p]
    assert any('embeds ../assets/theme.rmc' in p for p in embeds) and any('embeds ../assets/gone.rmc' in p for p in embeds),embeds   # no embedding at all
    (island/'assets'/'ASSETS.md').write_text(listing+'| theme.rmc | music by the author: original, not game audio | CC BY 4.0 |\n')
    (island/'src'/'mod.c').write_text('/* the music: read from assets/theme.rmc with wwhd_asset_read as it plays */\n')
    assert not any(p.startswith('island') for p in scan(root,Path(sys.argv[1])) if 'assets' in p or 'embeds' in p),scan(root,Path(sys.argv[1]))
assert MAX_STAGE_MOD_ASSETS==96*1024*1024
print('Music asset checks passed: .rmc decodes fully, 8 MiB per file, 16/96 MiB per mod, original stated, no .incbin/#embed')
