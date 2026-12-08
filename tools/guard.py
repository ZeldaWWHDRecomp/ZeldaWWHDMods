#!/usr/bin/env python3
"""Source/package policy checks. Static checks support review; they are not a sandbox."""
import argparse
import ast
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import zipfile

EXTENSIONS = {'.rpx','.rpl','.wud','.wux','.wua','.szs','.pack','.bfres','.sarc','.arc','.bfsar','.bfstm','.msbt','.bmg','.bti','.bdl','.bmd','.gcm','.iso','.sav'}
BINARIES = {'.elf','.o','.a','.so','.dll','.dylib','.exe','.zip','.gz','.xz','.7z','.rar','.png','.jpg','.jpeg','.gif','.webp','.bin','.wasm','.pyc'}
TEXT = {'.c','.h','.cpp','.hpp','.mm','.m','.py','.md','.txt','.json','.yml','.yaml','.patch','.gitignore'}
MAGIC = (b'Yaz0',b'SARC',b'RARC',b'FRES',b'FSAR',b'FSTM',b'RVZ\x01',b'WIA\x01')
BINARY_MAGIC = (b'\x7fELF',b'MZ',b'PK\x03\x04',b'\x1f\x8b',b'7z\xbc\xaf\x27\x1c',b'\xfe\xed\xfa\xce',b'\xce\xfa\xed\xfe',b'\xfe\xed\xfa\xcf',b'\xcf\xfa\xed\xfe',b'\xca\xfe\xba\xbe')
FORBIDDEN = (b'NOT FOR '+b'PUBLICATION', b'gabi::'+b'call<')
PATTERNS = [re.compile(rb'WWHD_'+rb'FUNC\s*\(\s*0x'),re.compile(rb'VER'+rb'IFY\s*\(\s*0x')]
MAX_FILE = 2 * 1024 * 1024
MAX_TOTAL = 32 * 1024 * 1024
# Licensed original artwork and music (images, 3D models, .rmc music in the rime codec, see rmc.py) that cannot come
# from a generator: flat files in <mod>/assets/, each listed with its author and licence in <mod>/assets/ASSETS.md, music
# also stated "original, not game audio" on its line. Never game material.
ASSET_MAGIC = {'.png': b'\x89PNG\r\n\x1a\n', '.glb': b'glTF\x02\x00\x00\x00', '.rmc': b'RMC1'}
ASSET_NAME = re.compile(r'[a-z0-9][a-z0-9_-]{0,63}\.(png|glb|rmc)')
AUDIO = {'.rmc'}
# .incbin/#embed in guest source: only a .rmc asset of the same mod, from src/ (../assets/) or a flat mod.c (assets/)
EMBED = re.compile(r'(?:\.incbin|#\s*embed)\s*\\?["<]([^"\\>]*)')
EMBED_ASSET = re.compile(r'(?:\.\./)?assets/[a-z0-9][a-z0-9_-]{0,63}\.rmc')
MAX_ASSET = 8 * 1024 * 1024
MAX_MOD_ASSETS = 16 * 1024 * 1024
# A mod that brings stages of its own (its manifest's "stages": rooms, their models and textures, its music) may use
# more: the sky island's island and dungeon together (80.1 MiB of art plus its music), rounded up to the next 16 MiB step, at most 96 MiB.
MAX_STAGE_MOD_ASSETS = 96 * 1024 * 1024
MAX_ASSETS = 256 * 1024 * 1024
assert MAX_STAGE_MOD_ASSETS <= 96 * 1024 * 1024 and MAX_STAGE_MOD_ASSETS % (16 * 1024 * 1024) == 0
SETUP_MODULES = {'argparse','struct','zlib','math','json','hashlib','binascii','collections','itertools','functools','re','safe_io','bz2','lzma','compression'}
DANGEROUS = {'exec','eval','compile','__import__','getattr','setattr','delattr','globals','locals','vars','open','breakpoint','input','help','memoryview','FileIO','BufferedWriter','TextIOWrapper','BZ2File','LZMAFile','ZstdFile','GzipFile','FileType'}


def load_release_guard(sdk):
    spec = importlib.util.spec_from_file_location('port_guard', sdk / 'tools/release/guard.py')
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def licensed_asset(name):
    """<mod>/assets/<flat name>.png|.glb|.rmc: the only place binary artwork and music may be committed."""
    parts=Path(name).parts
    return len(parts)==3 and parts[1]=='assets' and bool(ASSET_NAME.fullmatch(parts[2]))


def _rmc():
    """the .rmc checker beside this file (CI copies the trusted base's guard.py and rmc.py together)"""
    spec=importlib.util.spec_from_file_location('wwhd_mods_rmc',Path(__file__).resolve().parent/'rmc.py')
    if spec is None or not Path(spec.origin).is_file(): return None
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);return module


rmc=_rmc()


def check_asset(name, data):
    problems=[]
    suffix=Path(name).suffix.lower()
    if not data.startswith(ASSET_MAGIC[suffix]): problems.append(name+': asset content does not match its type')
    elif suffix=='.rmc' and len(data)<=MAX_ASSET:      # music: must decode fully with the reference decoder
        if rmc is None: problems.append(name+': tools/rmc.py (the .rmc checker) missing')
        else: problems.extend(name+': '+problem for problem in rmc.check(data))
    if len(data)>MAX_ASSET: problems.append(name+': asset exceeds 8 MiB')
    return problems


def mod_asset_limit(root, mod):
    """16 MiB per mod; a mod with stages of its own (manifest "stages") MAX_STAGE_MOD_ASSETS"""
    try: manifest=json.loads((root/mod/'manifest.json').read_text())
    except (OSError,ValueError): return MAX_MOD_ASSETS
    return MAX_STAGE_MOD_ASSETS if isinstance(manifest,dict) and manifest.get('stages') else MAX_MOD_ASSETS


def check(name, data, release, source=False):
    problems=[]
    release.check_entry(name,data,problems)
    suffix=Path(name).suffix.lower()
    if suffix in EXTENSIONS: problems.append(name+': game payload extension')
    if data.startswith(MAGIC): problems.append(name+': game archive/resource magic')
    if any(marker in data for marker in FORBIDDEN) or any(pattern.search(data) for pattern in PATTERNS): problems.append(name+': non-public or recompiled material marker')
    if source and licensed_asset(name): return problems+check_asset(name,data)
    if source:
        parts=Path(name).parts
        if any(part.startswith('.') and not (i==0 and part=='.github') for i,part in enumerate(parts)) and name!='.gitignore':
            problems.append(name+': hidden source path refused')
        if suffix in BINARIES or data.startswith(BINARY_MAGIC): problems.append(name+': compiled/archive/binary source refused')
        if suffix not in TEXT and Path(name).name not in {'LICENSE','COPYING','CODEOWNERS','.gitignore'}: problems.append(name+': unrecognised source type')
        if len(data)>MAX_FILE: problems.append(name+': source exceeds 2 MiB')
        try: text=data.decode('utf-8')
        except UnicodeDecodeError: problems.append(name+': source must be UTF-8 text')
        else:
            if any(ord(c)<32 and c not in '\t\n\r' for c in text): problems.append(name+': control byte in text source')
            # Long encoded payloads and minified lines need a readable source representation.
            if re.search(r'[A-Za-z0-9+/]{1024,}={0,2}',text) or re.search(r'(?:\\x[0-9a-fA-F]{2}){128,}',text): problems.append(name+': encoded blob refused')
            if re.search(r'(?:0x[0-9a-fA-F]{2}\s*,\s*){128,}',text): problems.append(name+': encoded byte array refused')
            # .incbin / #embed only of a .rmc asset of the mod (scan() checks that it exists and is listed); never of other data
            for embedded in EMBED.findall(text):
                if not EMBED_ASSET.fullmatch(embedded): problems.append(name+': embedded data refused ('+embedded+'): only a .rmc asset of the mod')
            if any(len(line)>4096 for line in text.splitlines()): problems.append(name+': minified/oversized source line')
    return problems


def setup_policy(name, data, helper=False, local_modules=(), pure=False):
    problems=[]
    try: tree=ast.parse(data,filename=name)
    except (SyntaxError,ValueError) as error: return [name+': invalid setup Python: '+str(error)]
    parents={child:parent for parent in ast.walk(tree) for child in ast.iter_child_nodes(parent)}
    safe_aliases={alias.asname or alias.name for node in ast.walk(tree) if isinstance(node,ast.Import) for alias in node.names if alias.name=='safe_io'}
    modules=(SETUP_MODULES-({'safe_io'} if pure else set())) | set(local_modules) | ({'os','pathlib','sys','stat','tempfile'} if helper else set())
    for node in ast.walk(tree):
        if isinstance(node,(ast.Import,ast.ImportFrom)):
            names=[alias.name for alias in node.names] if isinstance(node,ast.Import) else [node.module or '']
            if not helper and any(alias.name.startswith('_') or alias.name in DANGEROUS or alias.name in {'os','sys','pathlib','tempfile','safe_io','Path','Context','arguments','io','builtins','importlib','subprocess','socket','ctypes','pickle'} for alias in node.names) and isinstance(node,ast.ImportFrom):
                problems.append(name+': private or capability symbol import refused')
            if isinstance(node,ast.ImportFrom) and node.level: problems.append(name+': relative setup imports refused')
            if not helper and isinstance(node,ast.ImportFrom) and (node.module or '').split('.')[0]=='safe_io':
                problems.append(name+': import safe_io as a module; only arguments() is exported')
            for module in names:
                if not helper and module.startswith('safe_io.'):
                    problems.append(name+': safe_io submodule imports refused')
                if module.split('.')[0] not in modules: problems.append(name+': setup import refused: '+module)
        if not helper and isinstance(node,ast.Name) and node.id in safe_aliases:
            parent=parents.get(node);call=parents.get(parent)
            if not (isinstance(parent,ast.Attribute) and parent.value is node and parent.attr=='arguments' and isinstance(call,ast.Call) and call.func is parent and not call.args and not call.keywords):
                problems.append(name+': safe_io is only available as arguments() with original command-line context')
        if isinstance(node,ast.Name) and (node.id in (DANGEROUS - ({'open'} if helper else set())) or (node.id.startswith('__') and node.id!='__name__')):
            problems.append(name+': dynamic or unsafe setup name: '+node.id)
        if isinstance(node,ast.Attribute):
            if node.attr.startswith('__') or (not helper and node.attr.startswith('_')): problems.append(name+': private setup access refused')
            if not helper and node.attr in {'os','sys','pathlib','tempfile','safe_io','Path','Context','io','builtins','importlib','subprocess','socket','ctypes','pickle'}:
                problems.append(name+': raw capability/module export refused: '+node.attr)
            if not helper and node.attr in DANGEROUS: problems.append(name+': unsafe setup effect constructor: '+node.attr)
            if node.attr in {'system','popen','spawn','execv','execve','fork','connect','urlopen'}: problems.append(name+': process/network effect refused: '+node.attr)
            if not helper and node.attr in {'open','write','write_bytes','write_text','mkdir','unlink','rename','replace','rmdir','remove','system','popen','load','loads','decompressobj','read_bytes','read_text','FileType'}:
                # json.loads and zlib decompression are ordinary parsing, not execution.
                if node.attr not in {'loads','decompressobj'}: problems.append(name+': direct setup effect refused: '+node.attr)
        if isinstance(node,(ast.Global,ast.Nonlocal)): problems.append(name+': setup global rebinding refused')
    return sorted(set(problems))


def setup_files(folder,manifest):
    result=set()
    for step in manifest.get('setup',[]):
        if step.get('type')!='run_tool': continue
        tool=step.get('tool',step.get('path',''))
        if not isinstance(tool,str) or not tool.endswith('.py') or '\\' in tool or ':' in tool or tool.startswith('/') or any(p in {'','..','.'} for p in tool.split('/')):
            raise ValueError('Unsafe setup tool path')
        result.add(tool)
    # All packaged setup helpers are checked, even if not reachable by today's imports.
    tools=folder/'tools'
    if tools.exists(): result.update(p.relative_to(folder).as_posix() for p in tools.rglob('*.py'))
    return sorted(result)


def scan(root,sdk,packages=False):
    release=load_release_guard(sdk)
    problems=[]
    if packages: paths=sorted(root.glob('*.zip'))+[root/'index.json']
    else:
        names=subprocess.check_output(['git','-C',str(root),'ls-files','-z','--cached','--others','--exclude-standard'])
        paths=[root/name.decode() for name in names.split(b'\0') if name]
    total=0;assets={}
    for path in paths:
        name=path.relative_to(root).as_posix()
        if path.is_symlink(): problems.append(name+': symlink refused'); continue
        if not path.is_file(): problems.append(name+': non-regular file refused'); continue
        size=path.stat().st_size
        if not packages and licensed_asset(name):
            assets.setdefault(Path(name).parts[0],[]).append((Path(name).parts[2],size))
            if size>MAX_ASSET: problems.append(name+': asset exceeds 8 MiB');continue
        else:
            total+=size
            if not packages and size>MAX_FILE: problems.append(name+': source exceeds 2 MiB');continue
        if packages and size>256*1024*1024: problems.append(name+': package artifact exceeds 256 MiB');continue
        data=path.read_bytes()
        problems.extend(check(name,data,release,source=not packages))
        if not packages and path.suffix.lower() in {'.c','.h','.s'}:
            for embedded in EMBED.findall(data.decode('utf-8','replace')):
                target=os.path.normpath(os.path.join(os.path.dirname(name),embedded)).replace(os.sep,'/')
                if EMBED_ASSET.fullmatch(embedded) and not (licensed_asset(target) and target.split('/')[0]==name.split('/')[0] and (root/target).is_file()):
                    problems.append(name+': embeds '+embedded+', which is not a .rmc asset of this mod')
        if packages and path.suffix.lower()=='.zip':
            with zipfile.ZipFile(path) as archive:
                if len(archive.infolist())>4096 or sum(info.file_size for info in archive.infolist())>512*1024*1024:
                    problems.append(name+': expanded package inventory exceeds limits');continue
                for info in archive.infolist():
                    if info.is_dir(): continue
                    if info.file_size>128*1024*1024: problems.append(info.filename+': oversized package file');continue
                    if (info.external_attr>>16)&0o170000==0o120000: problems.append(info.filename+': package symlink refused')
                    problems.extend(check(name+'/'+info.filename,archive.read(info),release))
    if not packages:
        if total>MAX_TOTAL: problems.append('source inventory exceeds 32 MiB')
        if sum(size for files in assets.values() for _,size in files)>MAX_ASSETS: problems.append('licensed asset inventory exceeds %d MiB'%(MAX_ASSETS>>20))
        for mod,files in sorted(assets.items()):
            limit=mod_asset_limit(root,mod)
            if sum(size for _,size in files)>limit: problems.append(mod+': licensed assets exceed %d MiB'%(limit>>20))
            provenance=root/mod/'assets'/'ASSETS.md'
            if provenance.is_symlink() or not provenance.is_file(): problems.append(mod+': assets/ASSETS.md (author and licence of each asset) missing');continue
            text=provenance.read_text(errors='replace')
            if not re.search(r'licen[cs]e',text,re.I): problems.append(mod+': assets/ASSETS.md must state the licence')
            for file,_ in files:
                if not re.search(r'(?<![A-Za-z0-9_.-])'+re.escape(file)+r'(?![A-Za-z0-9_.-])',text): problems.append(mod+'/assets/'+file+': not listed in assets/ASSETS.md')
            # music: on its own line, the statement that it is original (composed for the mod), not game audio
            for file,_ in files:
                if Path(file).suffix in AUDIO and not any(file in line and re.search(r'\boriginal\b',line,re.I) and re.search(r'not\s+(?:the\s+)?game(?:\'s)?\s+audio',line,re.I) for line in text.splitlines()):
                    problems.append(mod+'/assets/'+file+': its line in assets/ASSETS.md must say it is original, not game audio')
        for manifest_path in sorted(root.glob('*/manifest.json')):
            folder=manifest_path.parent
            manifest=json.loads(manifest_path.read_text())
            for required in ('README.md','LICENSE'):
                if not (folder/required).is_file(): problems.append(folder.name+': missing '+required)
            try:
                for name in setup_files(folder,manifest):
                    path=folder/name
                    if path.is_symlink() or not path.is_file(): problems.append(str(path)+': missing/symlink setup tool');continue
                    problems.extend(setup_policy(folder.name+'/'+name,path.read_text(),helper=folder.name=='gc-minimap' and name=='tools/safe_io.py',local_modules=[Path(item).stem for item in setup_files(folder,manifest)]))
            except ValueError as error: problems.append(folder.name+': '+str(error))
    if not packages and (root/'catalogue.json').exists():
        source=json.loads((root/'catalogue.json').read_text())
        for entry in source['mods']:
            if 'art_generator' not in entry: continue
            ident=entry.get('id','');generator=entry['art_generator']
            if not re.fullmatch(r'[a-z0-9][a-z0-9_-]{0,63}',ident) or generator!='generate_art.py':
                problems.append('Unsafe original-art generator declaration');continue
            path=root/ident/generator
            if path.is_symlink() or not path.is_file(): problems.append(ident+': missing/symlink original-art generator');continue
            problems.extend(setup_policy(ident+'/'+generator,path.read_text(),pure=True))
    return problems


def protected_pr_changes(root, base):
    changed=subprocess.check_output(['git','-C',str(root),'diff','--name-only',base,'HEAD'],text=True).splitlines()
    protected={'index.json','sdk.json','gc-minimap/tools/safe_io.py','.github/CODEOWNERS'}
    return [name+': protected policy/generated file; maintainer-reviewed integration required' for name in changed
            if name in protected or name.startswith('.github/workflows/') or name.startswith('tools/') or name.startswith('gc-minimap/tests/')]


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    parser.add_argument('--sdk',type=Path,required=True)
    parser.add_argument('--packages',action='store_true')
    parser.add_argument('--pr-base', help='Trusted base revision; protected generated/policy files may not change in PRs')
    args=parser.parse_args()
    problems=scan(args.root.resolve(),args.sdk.resolve(),args.packages)
    if args.pr_base: problems.extend(protected_pr_changes(args.root,args.pr_base))
    for problem in problems: print(problem)
    raise SystemExit(bool(problems))
