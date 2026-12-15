"""Convert upstream RGBA PNG sprites to monochrome masks without dependencies."""
from pathlib import Path
import struct,zlib,json
r=Path(__file__).resolve().parents[1]
def png(path):
 b=path.read_bytes();w,h,depth,color=struct.unpack('>IIBB',b[16:26]);assert depth==8 and color in (2,6);channels=4 if color==6 else 3;p=8;data=b''
 while p<len(b):
  n=struct.unpack_from('>I',b,p)[0];t=b[p+4:p+8]
  if t==b'IDAT':data+=b[p+8:p+8+n]
  p+=n+12
 raw=zlib.decompress(data);stride=w*channels;rows=[];prior=bytearray(stride);p=0
 for y in range(h):
  f=raw[p];p+=1;row=bytearray(raw[p:p+stride]);p+=stride
  for x in range(stride):
   a=row[x-channels] if x>=channels else 0;bb=prior[x];c=prior[x-channels] if x>=channels else 0
   if f==1:v=a
   elif f==2:v=bb
   elif f==3:v=(a+bb)//2
   elif f==4:
    q=a+bb-c;ds=[abs(q-a),abs(q-bb),abs(q-c)];v=[a,bb,c][ds.index(min(ds))]
   else:assert f==0;v=0
   row[x]=(row[x]+v)&255
  rows.append(row);prior=row
 if channels==3:
  rows=[bytearray(v for x in range(w) for v in tuple(row[x*3:x*3+3])+(255,)) for row in rows]
 return w,h,rows
out=[];meta={}
for name,file,fw,fh,dw,dh in [('squid','invader1.png',16,16,16,16),('crab','invader2.png',22,16,22,16),('saucer','invader3.png',24,16,24,16),('life','ship.png',26,16,13,8),('ship','ship.png',26,16,26,16),('shot','bullet2.png',2,12,2,12),('enemy_shot','bullet.png',12,14,12,14),('explosion','boom.png',26,16,26,16),('death','explode.png',30,16,30,16),('ufo','mothership.png',48,21,48,21)]:
 w,h,rows=png(r/'reference/phaser-space-invaders/assets'/file);count=w//fw;packed=[];pitch=(dw+7)//8
 for frame in range(count):
  for y in range(dh):
   line=[0]*pitch
   for x in range(dw):
    p=(frame*fw+x*fw//dw)*4;rgba=rows[y*fh//dh][p:p+4]
    if rgba[3]>=128 and max(rgba[:3])>48:line[x//8]|=128>>(x&7)
   packed+=line
 out.append('static const uint8_t art_'+name+'['+str(len(packed))+']={'+','.join(map(str,packed))+'};')
 meta[name]=dict(width=dw,height=dh,frames=count,pitch=pitch)
(r/'lisa/art.h').write_text('\n'.join(out)+'\n');(r/'build/art.json').write_text(json.dumps(meta,indent=2));print(meta)
# The exact Phaser arcade bitmap font, reduced on its original 4-pixel grid.
import xml.etree.ElementTree as ET
fw,fh,fontrows=png(r/'reference/phaser-space-invaders/assets/arcade.png')
glyphs={int(c.get('id')):{k:int(v) for k,v in c.attrib.items() if k not in ('letter',)} for c in ET.parse(r/'reference/phaser-space-invaders/assets/arcade.xml').findall('.//char')}
font=[]
for code in range(32,91):
 c=glyphs.get(code);rows=[]
 for y in range(8):
  bits=0
  for x in range(8):
   if c:
    gx=x*4+2-c['xoffset'];gy=y*4+2-c['yoffset']
    if 0<=gx<c['width'] and 0<=gy<c['height']:
     p=(c['x']+gx)*4
     if fontrows[c['y']+gy][p+3]>128:bits|=128>>x
  rows.append(bits)
 font.append(rows)
# Slash is absent in this font; provide a matching one-pixel diagonal.
font[47-32]=[0,2,4,8,16,32,64,0]
(r/'lisa/font.h').write_text('static const unsigned char font[59][8]={\n'+',\n'.join('{'+','.join(map(str,row))+'}' for row in font)+'\n};\n')
