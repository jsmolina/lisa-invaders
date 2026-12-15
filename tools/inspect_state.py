from pathlib import Path
import struct,json
r=Path(__file__).resolve().parents[1];symbols=json.loads((r/'build/symbols.json').read_text());ram=(r/'os-ram.bin').read_bytes();engine=(r/'build/engine.bin').read_bytes()
prefix=engine[symbols['font']:symbols['font']+256]
positions=[];start=0
while True:
 pos=ram.find(prefix,start)
 if pos<0:break
 start=pos+1;base=pos-symbols['font']
 if base<0 or base+symbols['__bss_end']>len(ram):continue
 state=ram[base+symbols['state']];count=ram[base+symbols['alien_count']]
 if 0<=state<=3 and 0<=count<=55:positions.append(base)
assert len(positions)==1,positions
base=positions[0];print('physical base',hex(base))
report={k:ram[base+symbols[k]] for k in ['state','paused','lives','alien_count','control_mode','wave']}
report.update({k:struct.unpack_from('>H',ram,base+symbols[k])[0] for k in ['ticks','score','ship_x','fleet_x','fleet_y']})
report['player_shots']=sum(ram[base+symbols['player_bullets']+i*14+12]!=0 for i in range(3))
bits=ram[base+symbols['bitmap']:base+symbols['bitmap']+32760];screen=(r/'os-screen.bin').read_bytes()
report['window_byte_differences']=sum(a!=b for y in range(320) for a,b in zip(bits[y*90:y*90+80],screen[(y+30)*90+5:(y+30)*90+85]))
print(json.dumps(report,indent=2));(r/'build/state.json').write_text(json.dumps(report,indent=2))
