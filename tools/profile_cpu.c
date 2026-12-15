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
static unsigned long long histogram[65536];static unsigned calls;static unsigned long long cycles,total;
static void call(unsigned command,unsigned keys,unsigned pressed,unsigned pause){unsigned i;unsigned p=0x50000,s=0x70000;
 m68k_write_memory_16(p,command);m68k_write_memory_16(p+2,keys);m68k_write_memory_16(p+4,pressed);m68k_write_memory_16(p+6,pause);
 m68k_write_memory_32(s,0x68000);m68k_write_memory_32(s+4,p);
 m68k_set_reg(M68K_REG_SP,s);m68k_set_reg(M68K_REG_PC,0x20000);
 cycles=0;
 for(i=0;i<20000000;i++){if(m68k_get_reg(NULL,M68K_REG_PC)==0x68000)break;{unsigned pc=m68k_get_reg(NULL,M68K_REG_PC),c=m68k_execute(1);cycles+=c;if(pc>=0x20000&&pc<0x40000)histogram[(pc-0x20000)/2]+=c;}}
 if(command==17&&calls++>0){total+=cycles;if(calls<200)printf("frame %u: %llu cycles (%.1f ms at 5 MHz)\n",calls,cycles,cycles/5000.0);}
 {
 unsigned bitmap=m68k_read_memory_32(p+8),count=m68k_read_memory_16(p+12),j,y;
 if(count>192)exit(8);
 for(j=0;j<count;j++){
  unsigned q=p+20+j*8,top=m68k_read_memory_16(q),left=m68k_read_memory_16(q+2),bottom=m68k_read_memory_16(q+4),right=m68k_read_memory_16(q+6);
  if(top>=bottom||bottom>320||left>=right||right>640||left%8||right%8)exit(9);
  for(y=top;y<bottom;y++)memcpy(window+y*80+left/8,mem+bitmap+y*90+left/8,(right-left)/8);
 }
 for(y=0;y<320;y++)if(memcmp(window+y*80,mem+bitmap+y*90,80)){fprintf(stderr,"dirty update mismatch row %u\n",y);exit(10);}
 }
 if(i==20000000){fprintf(stderr,"engine hung PC %x\n",m68k_get_reg(NULL,M68K_REG_PC));exit(3);}
}
int main(int argc,char**argv){unsigned char file[131072];FILE*f;unsigned size,n,i,p;unsigned state;
 if(argc<2)return 1;f=fopen(argv[1],"rb");n=fread(file,1,sizeof file,f);fclose(f);size=u32(file+4);memcpy(mem+0x20000,file+32,size);
 for(p=32+size;p<n;p+=4){unsigned o=u32(file+p)+0x20000;m68k_write_memory_32(o,m68k_read_memory_32(o)+0x20000);}
 m68k_write_memory_32(0,0x70000);m68k_write_memory_32(4,0x20000);m68k_init();m68k_set_cpu_type(M68K_CPU_TYPE_68000);m68k_pulse_reset();
 call(0,0,0,0);state=m68k_read_memory_16(0x50010);if(state!=0){fprintf(stderr,"title state %u\n",state);return 4;}
 f=fopen("preview/title-ram.bin","wb");fwrite(mem,1,sizeof mem,f);fclose(f);
 call(17,0,16,0);for(i=0;i<85;i++)call(17,0,0,0);
 state=m68k_read_memory_16(0x50010);if(state!=1){fprintf(stderr,"play state %u\n",state);return 5;}
 call(17,0,0,1);if(m68k_read_memory_16(0x50012)!=1)return 6;
 f=fopen("preview/game-ram.bin","wb");fwrite(mem,1,sizeof mem,f);fclose(f);
 for(i=0;i<10;i++)call(20,0,0,0);if(m68k_read_memory_16(0x50012)!=1)return 7;
 f=fopen("build/pc-cycles.bin","wb");fwrite(histogram,sizeof histogram,1,f);fclose(f);
 printf("PASS native 68000 title, start, 12 game updates, pause, paused batching, dirty rectangles\n");return 0;
}
