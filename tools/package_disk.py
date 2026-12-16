#!/usr/bin/env python3
"""Package native tool 205 in a copy of the public Minesweeper tool disk."""
import argparse, contextlib, struct, shutil, sys
from pathlib import Path
from unittest.mock import patch

p=argparse.ArgumentParser(description='Package the Lisa application into a public template disk')
p.add_argument('--filesystem-tools', type=Path)
p.add_argument('--template', type=Path)
a=p.parse_args()
repo=Path(__file__).resolve().parents[1]
work=Path(__import__('os').getenv('LISA_OS_WORK',repo.parent/'lisa-os-work')).resolve()
filesystem=a.filesystem_tools or work/'filesystem'
template=a.template or work/'minesweeper/los_minesweeper.dc42'
if not filesystem.is_dir():
    raise SystemExit(f'Missing Lisa filesystem tools: {filesystem}')
if not template.is_file():
    raise SystemExit(f'Missing LOS Minesweeper template disk: {template}')
sys.path.insert(0,str(filesystem.resolve()))
from LisaFileSystemToolPerFile import FileSystemWithPerFileCommands
from LisaFileSystemTool import parse_catalog_database
b=Path(__file__).resolve().parents[1]/'build'
out=b/'space-invaders-los31.dc42'
shutil.copyfile(template,out)
resources={'{T207}Obj':'NP.OBJ','{T207}ENGINE':'NP-ENGINE.BIN','{T207}PHRASE':'NP.PHRASE'}
with (b/'package.log').open('w') as log, contextlib.redirect_stdout(log):
    fs=FileSystemWithPerFileCommands(str(out))
    for name,*_ in fs._all_files():
        if name.upper().startswith('{T201}'):
            assert fs.delete_file(name)==0
    cat=bytearray(fs.read_file_as_bytes('{!CATALOG}',binary=True))
    first,last,n,size=struct.unpack_from('>IIIH',cat,8)
    changed=0
    blocks=sum((len((b/file).read_bytes())+511)//512+1 for file in resources.values())
    for off in range(first,len(cat)-size+1,size):
        d=off+size-12
        count,kind=struct.unpack_from('>HH',cat,d)
        if kind!=0x9999: continue
        for i in range(count):
            pos=off+struct.unpack_from('>H',cat,d-2-2*i)[0]
            length,rel=struct.unpack_from('>hh',cat,pos+4)
            if cat[pos+rel:pos+rel+length]!=b'Minesweeper': continue
            struct.pack_into('>h',cat,pos+4,10)
            cat[pos+rel:pos+rel+11]=b'Space Inv.\0'
            if struct.unpack_from('>h',cat,pos+12)[0]==24:
                assert struct.unpack_from('>i',cat,pos+42)[0]==201
                struct.pack_into('>i',cat,pos+42,207)
                struct.pack_into('>hhhh',cat,pos+18,30,40,350,680)
                struct.pack_into('>i',cat,pos+38,blocks)
                changed+=1
    assert changed==1
    (b/'CATALOG.BIN').write_bytes(cat)
    assert fs.put_file(str(b/'CATALOG.BIN'),'{!CATALOG}')==0
    for name,file in resources.items(): assert fs.put_file(str(b/file),name)==0
    with patch('builtins.input',return_value='y'): fs.rename_volume('Space Invaders')
    data=bytearray(out.read_bytes());data[:64]=struct.pack('64p',b'Space Invaders - Lisa OS');out.write_bytes(data)
    fs=FileSystemWithPerFileCommands(str(out))
    for name,file in resources.items(): assert fs.read_file_as_bytes(name,binary=True)==(b/file).read_bytes()
    parse_catalog_database(fs.read_file_as_bytes('{!CATALOG}',binary=True))
shutil.copyfile(out,out.with_suffix('.dc4'))
print(out)
