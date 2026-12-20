#include "sc_bubble.h"
#include <stddef.h>
#include <string.h>
static unsigned rune(const unsigned char *p,unsigned *cp){
 unsigned a=*p,n;
 if(a<0x80){*cp=a;return 1;}
 if(a>=0xc2&&a<=0xdf){*cp=a&31;n=2;}
 else if(a>=0xe0&&a<=0xef){*cp=a&15;n=3;}
 else if(a>=0xf0&&a<=0xf4){*cp=a&7;n=4;}
 else return 0;
 for(unsigned i=1;i<n;i++){if((p[i]&0xc0)!=0x80)return 0;*cp=(*cp<<6)|(p[i]&63);}
 if((n==3&&*cp<0x800)||(n==4&&*cp<0x10000)||(*cp>=0xd800&&*cp<=0xdfff)||*cp>0x10ffff)return 0;
 return n;
}
void sc_bubble_wrap(const char *in,char out[2][105]){
 memset(out,0,2*105);
 if(!in)return;
 const unsigned char *p=(const unsigned char *)in;
 unsigned row=0,used=0,cells=0;
 while(*p){
  unsigned cp=0,n=rune(p,&cp);
  if(!n){++p;continue;}
  if(cp<32 || cp==127){p+=n;continue;}
  const unsigned w=cp>=128?2:1;
  const unsigned max=row?32:34;
  if(cells+w>max){
   if(row==0){row=1;used=0;cells=0;continue;}
   memcpy(out[row]+used,"\xe2\x80\xa6",4);return;
  }
  memcpy(out[row]+used,p,n);used+=n;cells+=w;p+=n;
 }
}
