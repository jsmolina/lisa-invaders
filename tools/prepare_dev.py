from pathlib import Path
import sys, contextlib, struct, zipfile, os
r=Path(__file__).resolve().parents[1]
work=Path(os.getenv('LISA_OS_WORK',r.parent/'lisa-os-work')).resolve()
base=work/'minesweeper/LOS_Compilation_Base.image.zip'
if not base.is_file():
    raise SystemExit(f'Missing Lisa compilation base image: {base}')
sys.path.insert(0,str(work/'filesystem'))
from LisaFileSystemToolPerFile import FileSystemWithPerFileCommands
with zipfile.ZipFile(base) as z:data=z.read('LOS Compilation Base.image')
disk=r/'build/development.image';disk.write_bytes(data)
with (r/'build/import.log').open('w') as log,contextlib.redirect_stdout(log):
 fs=FileSystemWithPerFileCommands(str(disk))
 for p in (r/'workshop').glob('*.TEXT'):assert fs.put_file(str(p),p.name.replace('NP-','NP/',1))==0
 assert fs.put_file(str(r/'build/NP-ENGINE.BIN'),'NP/ENGINE.BIN')==0
raw=disk.read_bytes();n=len(raw)//532;data=bytearray(n*512);tags=bytearray(n*20)
for i in range(n):
 j=(i&~15)+((i*5)&15);p=j*532;data[i*512:(i+1)*512]=raw[p+20:p+532];tags[i*20:(i+1)*20]=raw[p:p+20]
def checksum(b):
 c=0
 for (v,) in struct.iter_unpack('>H',b):c=(c+v)&0xffffffff;c=((c>>1)|(c<<31))&0xffffffff
 return c
h=struct.pack('64p',b'Space Invaders development')+struct.pack('>IIIIBBH',len(data),len(tags),checksum(data),checksum(tags[20:]),0x5d,0x93,0x100)
(r/'build/development.dc42').write_bytes(h+data+tags)
print('Development disk ready')
