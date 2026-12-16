from pathlib import Path
import subprocess, os, struct, json, re, sys, shutil
r=Path(__file__).resolve().parents[1]
b=r/'build'
b.mkdir(exist_ok=True)
cross=os.getenv('CROSS','m68k-elf-')
python=sys.executable
def run(*a):return subprocess.check_output(a,text=True)
run(python,str(r/'tools/convert_assets.py'))
flags=['-m68000','-mshort','-O3','-ffreestanding','-fno-builtin','-fomit-frame-pointer','-Wall','-Wextra','-Wno-misleading-indentation','-I'+str(r/'lisa')]
run(cross+'gcc',*flags,'-c',str(r/'lisa/engine.c'),'-o',str(b/'engine.o'))
run(cross+'gcc',*flags,'-c',str(r/'lisa/game.c'),'-o',str(b/'game.o'))
elf=b/'engine.elf';run(cross+'gcc','-m68000','-mshort','-nostdlib','-Wl,--emit-relocs,-T,'+str(r/'lisa/engine.ld'),'-o',str(elf),str(b/'engine.o'),str(b/'game.o'),'-lgcc')
run(cross+'objcopy','-O','binary',str(elf),str(b/'engine.bin'))
syms={n:int(a,16) for a,t,n in (l.split() for l in run(cross+'nm','-n',str(elf)).splitlines() if len(l.split())==3)}
rel=[];active=False
for l in run(cross+'readelf','-rW',str(elf)).splitlines():
 if l.startswith('Relocation section'):active=any("'.rela"+v+"'" in l for v in ['.text','.rodata','.data'])
 p=l.split()
 if active and len(p)>2 and p[2].startswith('R_68K_'):
  if p[2]=='R_68K_32':rel.append(int(p[0],16))
  elif p[2] not in ['R_68K_PC16','R_68K_PC8','R_68K_PC32']:raise ValueError(l)
data=(b/'engine.bin').read_bytes();assert syms['los_entry']==0;assert all(v%2==0 and v+4<=len(data) for v in rel);assert syms['__bss_end']<120000
(b/'NP-ENGINE.BIN').write_bytes(struct.pack('>8I',0x4e504c31,len(data),syms['__bss_end'],syms['__bss_start'],0,len(rel),0,0)+data+b''.join(struct.pack('>I',v) for v in rel))
(b/'symbols.json').write_text(json.dumps(syms));print('Image',len(data),'Memory',syms['__bss_end'],'Relocations',len(rel))
