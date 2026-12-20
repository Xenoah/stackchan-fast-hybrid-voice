#include "sc_bubble.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
static void check_line(const char *s){
 unsigned cells=0;
 for(const unsigned char *p=(const unsigned char*)s;*p;){
  unsigned c=*p,n=1,cp=c;
  if(c>=0x80){
    if(c>=0xc2&&c<=0xdf){n=2;cp=c&31;}
    else if(c>=0xe0&&c<=0xef){n=3;cp=c&15;}
    else {assert(c>=0xf0&&c<=0xf4);n=4;cp=c&7;}
    for(unsigned i=1;i<n;i++){assert((p[i]&0xc0)==0x80);cp=(cp<<6)|(p[i]&63);}
    assert(cp>=(n==2?0x80u:n==3?0x800u:0x10000u));
    assert(cp<=0x10ffffu && (cp<0xd800u || cp>0xdfffu));
  }else assert(c>=32&&c!=127);
  cells+=n==1?1:2;
  p+=n;
 }
 assert(cells<=34);
}
int main(void){
 struct {uint32_t lo;char t[2][105];uint32_t hi;} box={0x12345678,{{0}},0x98765432};
 sc_bubble_wrap("こんにちは",box.t);
 assert(!strcmp(box.t[0],"こんにちは")&&!box.t[1][0]);
 sc_bubble_wrap("あああああああああああああああああい",box.t);
 assert(strlen(box.t[0])==51&&!strcmp(box.t[1],"い"));
 sc_bubble_wrap("1234567890123456789012345678901234567890123456789012345678901234567890",box.t);
 assert(strlen(box.t[0])==34 && !strcmp(box.t[1]+32,"…"));
 sc_bubble_wrap("a\xff\xf0\x80""b\nc",box.t);
 assert(!strcmp(box.t[0],"abc"));
 sc_bubble_wrap(0,box.t);assert(!box.t[0][0]&&!box.t[1][0]);
 uint32_t rng=1;
 for(unsigned n=0;n<10000;n++){
  char input[231];
  for(unsigned i=0;i<sizeof(input)-1;i++){
   rng=rng*1664525u+1013904223u;input[i]=(char)(rng>>24);
  }
  input[230]=0;
  sc_bubble_wrap(input,box.t);
  assert(box.lo==0x12345678 && box.hi==0x98765432);
  assert(memchr(box.t[0],0,105)&&memchr(box.t[1],0,105));
  check_line(box.t[0]);check_line(box.t[1]);
 }
 puts("Japanese wrap, ellipsis, malformed input and 10,000 byte sequences: OK");
}
