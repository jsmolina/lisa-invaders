#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "m68k.h"
static unsigned char mem[2097152],window[25600];
unsigned int m68k_read_memory_8(unsigned int a){if(a>=sizeof mem){fprintf(stderr,"read %x\n",a);exit(2);}return mem[a];}
unsigned int m68k_read_memory_16(unsigned int a){return (m68k_read_memory_8(a)<<8)|m68k_read_memory_8(a+1);}
unsigned int m68k_read_memory_32(unsigned int a){return (m68k_read_memory_16(a)<<16)|m68k_read_memory_16(a+2);}
unsigned int m68k_read_disassembler_8(unsigned int a){return m68k_read_memory_8(a);}
unsigned int m68k_read_disassembler_16(unsigned int a){return m68k_read_memory_16(a);}
unsigned int m68k_read_disassembler_32(unsigned int a){return m68k_read_memory_32(a);}
void m68k_write_memory_8(unsigned int a,unsigned int v){if(a>=sizeof mem){fprintf(stderr,"write %x\n",a);exit(2);}mem[a]=v;}
void m68k_write_memory_16(unsigned int a,unsigned int v){m68k_write_memory_8(a,v>>8);m68k_write_memory_8(a+1,v);}
void m68k_write_memory_32(unsigned int a,unsigned int v){m68k_write_memory_16(a,v>>16);m68k_write_memory_16(a+2,v);}
static unsigned u32(unsigned char*p){return (unsigned)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static unsigned object_base;
/* Require specific game artwork, independent of the renderer's object list. */
static void visible_sprite(unsigned slot,unsigned art,int x,int y){
 unsigned o=object_base+slot*18,bitmap=m68k_read_memory_32(0x50008),xx,yy,n=0;
 unsigned pitch=mem[o+12],w=m68k_read_memory_16(o+8),h=m68k_read_memory_16(o+10);
 if(mem[o+13]!=1||m68k_read_memory_32(o)!=art||
    (int16_t)m68k_read_memory_16(o+4)!=x||(int16_t)m68k_read_memory_16(o+6)!=y){
  fprintf(stderr,"missing/wrong gameplay sprite in slot %u: kind %u art %x x %d y %d expected art %x x %d y %d\n",slot,mem[o+13],m68k_read_memory_32(o),(int16_t)m68k_read_memory_16(o+4),(int16_t)m68k_read_memory_16(o+6),art,x,y);exit(16);
 }
 for(yy=0;yy<h;yy++)for(xx=0;xx<w;xx++)if(mem[art+yy*pitch+xx/8]&(128>>(xx&7))){
  if(mem[bitmap+(y+yy)*90+(x+xx)/8]&(128>>((x+xx)&7))){fprintf(stderr,"invisible sprite pixel in slot %u\n",slot);exit(17);}n++;
 }
 if(!n){fprintf(stderr,"empty sprite in slot %u\n",slot);exit(18);}
}
static void full_reference(unsigned bitmap){
 static unsigned char expected[25600];unsigned i,x,y;memset(expected,255,sizeof expected);
 if(!object_base)return;
 for(i=0;i<512;i++){unsigned o=object_base+i*18,art=m68k_read_memory_32(o),kind=mem[o+13],pitch=mem[o+12];int ox=(int16_t)m68k_read_memory_16(o+4),oy=(int16_t)m68k_read_memory_16(o+6),w=(int16_t)m68k_read_memory_16(o+8),h=(int16_t)m68k_read_memory_16(o+10),xx,yy;
  if(!kind)continue;
  for(yy=0;yy<h;yy++)for(xx=0;xx<w;xx++)if(ox+xx>=0&&ox+xx<640&&oy+yy>=0&&oy+yy<320){if(kind==2||(mem[art+yy*pitch+xx/8]&(128>>(xx&7))))expected[(oy+yy)*80+(ox+xx)/8]&=~(128>>((ox+xx)&7));}
 }
 for(y=0;y<320;y++)for(x=0;x<80;x++)if(expected[y*80+x]!=mem[bitmap+y*90+x]){fprintf(stderr,"full scene mismatch at %u,%u\n",x,y);exit(12);}
}
static void call(unsigned command,unsigned keys,unsigned pressed,unsigned pause){unsigned i;unsigned p=0x50000,s=0x70000;
 m68k_write_memory_16(p,command);m68k_write_memory_16(p+2,keys);m68k_write_memory_16(p+4,pressed);m68k_write_memory_16(p+6,pause);
 m68k_write_memory_32(s,0x68000);m68k_write_memory_32(s+4,p);
 m68k_set_reg(M68K_REG_SP,s);m68k_set_reg(M68K_REG_PC,0x20000);
 for(i=0;i<20000000;i++){if(m68k_get_reg(NULL,M68K_REG_PC)==0x68000)break;m68k_execute(1);}
 {
 unsigned bitmap=m68k_read_memory_32(p+8),count=m68k_read_memory_16(p+12),j,y;
 if(count>192)exit(8);
 for(j=0;j<count;j++){
  unsigned q=p+20+j*8,top=m68k_read_memory_16(q),left=m68k_read_memory_16(q+2),bottom=m68k_read_memory_16(q+4),right=m68k_read_memory_16(q+6);
  if(top>=bottom||bottom>320||left>=right||right>640||left%8||right%8)exit(9);
  for(y=top;y<bottom;y++)memcpy(window+y*80+left/8,mem+bitmap+y*90+left/8,(right-left)/8);
 }
 full_reference(bitmap);
 for(y=0;y<320;y++)if(memcmp(window+y*80,mem+bitmap+y*90,80)){fprintf(stderr,"dirty update mismatch row %u\n",y);exit(10);}
 }
 if(i==20000000){fprintf(stderr,"engine hung PC %x\n",m68k_get_reg(NULL,M68K_REG_PC));exit(3);}
}
int main(int argc,char**argv){unsigned char file[131072];FILE*f;unsigned size,n,i,p;unsigned state;
 if(argc>2)object_base=(unsigned)strtoul(argv[2],NULL,0)+0x20000;
 if(argc<2)return 1;f=fopen(argv[1],"rb");n=fread(file,1,sizeof file,f);fclose(f);size=u32(file+4);memcpy(mem+0x20000,file+32,size);
 for(p=32+size;p<n;p+=4){unsigned o=u32(file+p)+0x20000;m68k_write_memory_32(o,m68k_read_memory_32(o)+0x20000);}
 m68k_write_memory_32(0,0x70000);m68k_write_memory_32(4,0x20000);m68k_init();m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();
 call(0,0,0,0);state=m68k_read_memory_16(0x50010);if(state!=0){fprintf(stderr,"title state %u\n",state);return 4;}
 f=fopen("preview/title-ram.bin","wb");fwrite(mem,1,sizeof mem,f);fclose(f);
 call(16,0,16,0);if(m68k_read_memory_16(0x50010)!=0)return 13;
 call(17,0,0,0);
 {
  unsigned bitmap=m68k_read_memory_32(0x50008),x=47,y=26;
  if(!(mem[bitmap+y*90+x/8]&(128>>(x&7)))){fprintf(stderr,"starless background pixel is not clear\n");return 19;}
 }
 if(argc>5){unsigned ship_art=(unsigned)strtoul(argv[4],NULL,0)+0x20000,shot_art=(unsigned)strtoul(argv[5],NULL,0)+0x20000;
  visible_sprite(400,ship_art,307,278);
  call(17,0,128,0); /* Keyboard mode, not dependent on mouse target. */
  call(17,24,16,0); /* Move right and fire. */
  visible_sprite(400,ship_art,311,278);
  visible_sprite(404,shot_art,323,263);
  call(0,0,0,0);call(17,0,16,0);
 }
 for(i=0;i<180;i++)call(17,0,0,0);
 state=m68k_read_memory_16(0x50010);if(state!=1){fprintf(stderr,"play state %u\n",state);return 5;}
 call(17,0,0,1);if(m68k_read_memory_16(0x50012)!=1)return 6;
 f=fopen("preview/game-ram.bin","wb");fwrite(mem,1,sizeof mem,f);fclose(f);
 for(i=0;i<10;i++)call(20,0,0,0);if(m68k_read_memory_16(0x50012)!=1)return 7;
 if(argc>3){unsigned t=(unsigned)strtoul(argv[3],NULL,0)+0x20000,before;
  call(16,0,0,1);before=m68k_read_memory_16(t);
  call(16,0,0,0);if(m68k_read_memory_16(t)!=before)return 14;
  call(24,0,0,0);if((unsigned short)(m68k_read_memory_16(t)-before)!=8)return 15;
 }
 printf("PASS native 68000 visible ship, movement and manual shot, title, start, 180 game updates, pause, timer batching, dirty rectangles and full-scene pixel oracle\n");return 0;
}
