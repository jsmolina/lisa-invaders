"""Convert upstream RGBA PNG sprites to monochrome masks without dependencies."""
from pathlib import Path
import struct,zlib,json
r=Path(__file__).resolve().parents[1]
def png(path):
 b=path.read_bytes();w,h,depth,color=struct.unpack('>IIBB',b[16:26]);assert (depth,color)==(8,6);p=8;data=b''
 while p<len(b):
  n=struct.unpack_from('>I',b,p)[0];t=b[p+4:p+8]
  if t==b'IDAT':data+=b[p+8:p+8+n]
  p+=n+12
 raw=zlib.decompress(data);stride=w*4;rows=[];prior=bytearray(stride);p=0
 for y in range(h):
  f=raw[p];p+=1;row=bytearray(raw[p:p+stride]);p+=stride
  for x in range(stride):
   a=row[x-4] if x>=4 else 0;bb=prior[x];c=prior[x-4] if x>=4 else 0
   if f==1:v=a
   elif f==2:v=bb
   elif f==3:v=(a+bb)//2
   elif f==4:
    q=a+bb-c;ds=[abs(q-a),abs(q-bb),abs(q-c)];v=[a,bb,c][ds.index(min(ds))]
   else:assert f==0;v=0
   row[x]=(row[x]+v)&255
  rows.append(row);prior=row
 return w,h,rows
out=[];meta={}
for name,file,fw,fh,dw,dh in [('alien','invader32x32x4.png',32,32,26,17),('ship','player.png',28,21,23,12),('shot','bullet.png',6,36,5,19),('enemy_shot','enemy-bullet.png',9,9,7,5),('explosion','explode.png',128,128,64,43)]:
 w,h,rows=png(r/'assets/img'/file);count=w//fw;packed=[];pitch=(dw+7)//8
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
